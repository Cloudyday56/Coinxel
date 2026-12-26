#include "timeline.hpp"

#include <algorithm>
#include <cstdlib>

#include "price_model.hpp"

namespace sim {

namespace {

// What the written options cost to buy back at this price, and how many there are.
struct Written
{
    Cents value = 0;
    std::int64_t count = 0;
};

Written writtenAt(const std::vector<OptionHolding>& options, Cents price, int day, int jumpiness)
{
    Written result;
    for (const OptionHolding& o : options)
    {
        if (!o.written) continue;
        result.value += o.quantity * premium(o.terms.call, price, o.terms.strike,
                                             o.terms.expiry - day, jumpiness);
        result.count += o.quantity;
    }
    return result;
}

std::int64_t contracts(const std::vector<FutureHolding>& futures)
{
    std::int64_t count = 0;
    for (const FutureHolding& f : futures) count += f.quantity;
    return count;
}

// The deposit held against this many contracts, rounded up to a whole cent.
Cents depositFor(std::int64_t count, Cents price)
{
    return (count * price * Timeline::kFuturesDepositPercent + 99) / 100;
}

// The margin rules, in their stricter form for opening something and their
// looser one for keeping it.
//  - Futures: your cash alone must cover the deposit.
//  - Borrowed shares and written options: your equity (cash plus shares, minus
//    what buying the options back costs) must be at least a share of the value
//    you are exposed to, on top of any futures deposit.
bool covered(Cents cash, std::int64_t shares, const Written& written, std::int64_t futures, Cents price,
             bool opening)
{
    const int percent = opening ? Timeline::kOpenMarginPercent : Timeline::kKeepMarginPercent;
    const Cents deposit =
        futures * price * (opening ? Timeline::kFuturesDepositPercent : Timeline::kFuturesKeepPercent);
    if (futures > 0 && cash * 100 < deposit) return false;

    const std::int64_t exposed = std::max<std::int64_t>(0, -shares) + written.count;
    if (exposed == 0) return true;
    const Cents equity = cash + shares * price - written.value;
    return equity * 100 >= exposed * price * percent + deposit;
}

// Shares go from seller to buyer and money the other way, all or nothing.
// A seller who may go short can sell more than they own.
// 'reserved' is the buyer's cash held for futures. The seller's written options and
// futures matter only when the seller goes short.
Refusal trade(Portfolio& buyer, Portfolio& seller, Cents price, int quantity, bool sellerMayShort,
              Cents reserved, const Written& sellerWritten, std::int64_t sellerFutures)
{
    if (buyer.cash() < price * quantity) return Refusal::BuyerCash;
    if (reserved > 0 && buyer.cash() - reserved < price * quantity) return Refusal::Reserved;
    if (seller.shares() < quantity)
    {
        if (!sellerMayShort) return Refusal::SellerShares;
        // Would the lender accept the position this sale leaves behind?
        if (!covered(seller.cash() + price * quantity, seller.shares() - quantity, sellerWritten,
                     sellerFutures, price, true))
        {
            return Refusal::Margin;
        }
    }
    for (int i = 0; i < quantity; ++i)
    {
        // Neither can fail after the checks above.
        static_cast<void>(buyer.buy(price));
        if (seller.shares() > 0) static_cast<void>(seller.sell(price));
        else seller.sellShort(price);
    }
    return Refusal::None;
}

}  // namespace

namespace {

// Each shape is a few (day, price) points joined by straight lines.
struct Point
{
    int day;
    Cents price;
};

std::vector<Point> pointsFor(Shape shape)
{
    switch (shape)
    {
    case Shape::Rising: return { { 0, 10'000 }, { 59, 16'000 } };
    case Shape::Falling: return { { 0, 10'000 }, { 59, 5'500 } };
    case Shape::Dip: return { { 0, 10'000 }, { 29, 6'500 }, { 59, 12'500 } };
    case Shape::Peak: return { { 0, 10'000 }, { 29, 15'000 }, { 59, 9'000 } };
    case Shape::Waves:
        return { { 0, 10'000 }, { 7, 12'500 }, { 22, 7'500 }, { 37, 12'500 },
                 { 52, 7'500 }, { 59, 10'000 } };
    default: return { { 0, 10'000 }, { 59, 10'000 } };
    }
}

Cents along(const std::vector<Point>& points, int day)
{
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        const Point a = points[i - 1];
        const Point b = points[i];
        if (day <= b.day) return a.price + (b.price - a.price) * (day - a.day) / (b.day - a.day);
    }
    return points.back().price;
}

}  // namespace

Cents marginCallPrice(const Portfolio& portfolio)
{
    const std::int64_t owed = -portfolio.shares();
    if (owed <= 0) return 0;
    // cash - owed * p < keep% of (owed * p), solved for p.
    return portfolio.cash() * 100 / (owed * (100 + Timeline::kKeepMarginPercent)) + 1;
}

Timeline::Timeline(std::uint64_t seed)
{
    regenerate(seed);
}

void Timeline::regenerate(std::uint64_t seed, Shape shape)
{
    PriceModel model{ seed };
    const std::vector<Point> points = pointsFor(shape);
    prices_.clear();
    for (int day = 0; day < kDays; ++day)
    {
        // A shape gets a third of the random walk's wobble; Flat gets none.
        const Cents wobble = model.price() - PriceModel::kStartPrice;
        Cents value = model.price();
        if (shape == Shape::Flat) value = PriceModel::kStartPrice;
        else if (shape != Shape::Random) value = along(points, day) + wobble / 3;
        prices_.push_back(std::clamp(value, kMinPrice, kMaxPrice));
        for (int i = 0; i < 3; ++i) model.step();   // a day moves more than one tick
    }
}

void Timeline::setSettings(Settings settings)
{
    settings_.yourCash = std::clamp<Cents>(settings.yourCash, 0, Settings::kMaxCash);
    settings_.otherCash = std::clamp<Cents>(settings.otherCash, 0, Settings::kMaxCash);
    settings_.otherShares = std::clamp<std::int64_t>(settings.otherShares, 0, Settings::kMaxShares);
    settings_.jumpiness = std::clamp(settings.jumpiness, 1, Settings::kMaxJumpiness);
}

bool Timeline::restore(Settings settings, const std::vector<Cents>& prices,
                       const std::vector<Placed>& events)
{
    const auto within = [](auto value, auto low, auto high) { return value >= low && value <= high; };
    if (!within(settings.yourCash, Cents{ 0 }, Settings::kMaxCash)) return false;
    if (!within(settings.otherCash, Cents{ 0 }, Settings::kMaxCash)) return false;
    if (!within(settings.otherShares, std::int64_t{ 0 }, Settings::kMaxShares)) return false;
    if (!within(settings.jumpiness, 1, Settings::kMaxJumpiness)) return false;
    if (prices.size() != static_cast<std::size_t>(kDays) || events.size() > kMaxEvents) return false;
    for (Cents value : prices)
    {
        if (!within(value, kMinPrice, kMaxPrice)) return false;
    }
    for (const Placed& placed : events)
    {
        if (!within(placed.day, 0, kDays - 1)) return false;
        if (const Buy* buy = std::get_if<Buy>(&placed.action))
        {
            if (!within(buy->quantity, 1, kMaxQuantity)) return false;
        }
        else if (const Sell* sell = std::get_if<Sell>(&placed.action))
        {
            if (!within(sell->quantity, 1, kMaxQuantity)) return false;
        }
        else if (const Deposit* deposit = std::get_if<Deposit>(&placed.action))
        {
            if (!within(deposit->amount, kDepositAmount, Settings::kMaxCash)
                || deposit->amount % kDepositAmount != 0)
            {
                return false;
            }
        }
        else if (const OpenOption* open = std::get_if<OpenOption>(&placed.action))
        {
            if (!within(open->strike, kMinPrice, kMaxPrice) || !within(open->days, 1, kMaxOptionDays)
                || !within(open->quantity, 1, kMaxQuantity))
            {
                return false;
            }
        }
        else if (const OpenFuture* future = std::get_if<OpenFuture>(&placed.action))
        {
            if (!within(future->days, 1, kMaxOptionDays) || !within(future->quantity, 1, kMaxQuantity))
            {
                return false;
            }
        }
        else if (const CloseFuture* shut = std::get_if<CloseFuture>(&placed.action))
        {
            const int here = static_cast<int>(&placed - events.data());
            if (!within(shut->future, 0, here - 1)
                || !std::holds_alternative<OpenFuture>(events[static_cast<std::size_t>(shut->future)].action))
            {
                return false;
            }
        }
        else
        {
            // Here 'option' is a position in this list, and must point back to an opening.
            const CloseOption* close = std::get_if<CloseOption>(&placed.action);
            const int at = close ? close->option : std::get<Exercise>(placed.action).option;
            const int here = static_cast<int>(&placed - events.data());
            if (!within(at, 0, here - 1)
                || !std::holds_alternative<OpenOption>(events[static_cast<std::size_t>(at)].action))
            {
                return false;
            }
        }
    }

    settings_ = settings;
    prices_ = prices;
    events_.clear();
    std::vector<int> ids;   // the id each list position was given
    for (const Placed& placed : events)
    {
        Action action = placed.action;
        if (auto* close = std::get_if<CloseOption>(&action)) close->option = ids[close->option];
        if (auto* use = std::get_if<Exercise>(&action)) use->option = ids[use->option];
        if (auto* shut = std::get_if<CloseFuture>(&action)) shut->future = ids[shut->future];
        ids.push_back(add(placed.day, action));
    }
    return true;
}

void Timeline::nudge(int day, Cents delta, int radius)
{
    const int first = std::max(0, day - radius);
    const int last = std::min(kDays - 1, day + radius);
    for (int i = first; i <= last; ++i)
    {
        // Full change on the chosen day, fading out towards the edges.
        const Cents change = delta * (radius + 1 - std::abs(i - day)) / (radius + 1);
        Cents& value = prices_[static_cast<std::size_t>(i)];
        value = std::clamp(value + change, kMinPrice, kMaxPrice);
    }
}

void Timeline::paint(int fromDay, Cents fromPrice, int toDay, Cents toPrice)
{
    const int first = std::max(0, std::min(fromDay, toDay));
    const int last = std::min(kDays - 1, std::max(fromDay, toDay));
    for (int day = first; day <= last; ++day)
    {
        const Cents value = fromDay == toDay
            ? toPrice
            : fromPrice + (toPrice - fromPrice) * (day - fromDay) / (toDay - fromDay);
        prices_[static_cast<std::size_t>(day)] = std::clamp(value, kMinPrice, kMaxPrice);
    }
}

int Timeline::add(int day, Action action)
{
    day = std::clamp(day, 0, kDays - 1);
    // Money added again straight away joins the same entry, so holding the
    // button does not fill the list with hundreds of them.
    const Deposit* more = std::get_if<Deposit>(&action);
    if (more && !events_.empty() && events_.back().day == day)
    {
        Deposit* last = std::get_if<Deposit>(&events_.back().action);
        if (last && last->toOther == more->toOther && last->amount + more->amount <= Settings::kMaxCash)
        {
            last->amount += more->amount;
            return events_.back().id;
        }
    }
    events_.push_back({ day, action, nextId_ });
    return nextId_++;
}

bool Timeline::remove(int id)
{
    const auto refersTo = [id](const Event& e) {
        if (const auto* close = std::get_if<CloseOption>(&e.action)) return close->option == id;
        if (const auto* use = std::get_if<Exercise>(&e.action)) return use->option == id;
        if (const auto* shut = std::get_if<CloseFuture>(&e.action)) return shut->future == id;
        return false;
    };
    if (std::erase_if(events_, [id](const Event& e) { return e.id == id; }) == 0) return false;
    std::erase_if(events_, refersTo);
    return true;
}

bool Timeline::undo()
{
    if (events_.empty()) return false;
    events_.pop_back();
    return true;
}

Replay Timeline::replay(int day) const
{
    // Sort a copy by date. 'stable' keeps same-day events in the order they were added.
    std::vector<Event> ordered = events_;
    std::ranges::stable_sort(ordered, {}, &Event::day);

    Replay result;
    result.portfolio = Portfolio{ settings_.yourCash, 0, 0 };
    result.other = Portfolio{ settings_.otherCash, settings_.otherShares, PriceModel::kStartPrice };
    Portfolio& you = result.portfolio;
    Portfolio& other = result.other;
    // Every day is visited, not only those with events: a price change alone can
    // force a position to close, and options run out on their own.
    std::size_t next = 0;
    std::vector<OptionHolding>& options = result.options;
    std::vector<FutureHolding>& futures = result.futures;
    for (int today = 0; today <= std::min(day, kDays - 1); ++today)
    {
        const Cents current = price(today);
        const int jumpiness = settings_.jumpiness;

        // 1. Futures pay the day's price change, and end on their last day.
        payFutures(result, today);

        // Then options whose last day was yesterday. A profitable one is used for you.
        std::erase_if(options, [&](const OptionHolding& o) {
            if (o.terms.expiry >= today) return false;
            const Cents last = price(o.terms.expiry);
            const Cents payout = o.quantity * intrinsicValue(o.terms.call, o.terms.strike, last);
            const Cents amount = o.written ? -payout : payout;
            const Cents gain = o.written ? o.paid - payout : payout - o.paid;
            you.settle(amount, gain);
            result.settlements.push_back({ today, o, last, amount, gain, you.cash() });
            return true;
        });

        // 2. The margin check, before the day's trades so they act on what is left.
        const Written written = writtenAt(options, current, today, jumpiness);
        if (!covered(you.cash(), you.shares(), written, contracts(futures), current, false))
        {
            const std::int64_t closed = contracts(futures);
            futures.clear();
            const std::int64_t owed = std::max<std::int64_t>(0, -you.shares());
            const Cents realizedBefore = you.realized();
            const Cents cashBefore = you.cash();
            while (you.shares() < 0) you.forceCover(current);
            std::erase_if(options, [&](const OptionHolding& o) {
                if (!o.written) return false;
                const Cents cost = o.quantity * premium(o.terms.call, current, o.terms.strike,
                                                        o.terms.expiry - today, jumpiness);
                you.settle(-cost, o.paid - cost);
                return true;
            });
            result.calls.push_back({ today, owed, current, you.realized() - realizedBefore, you.cash(),
                                     static_cast<int>(written.count), cashBefore - you.cash(),
                                     static_cast<int>(closed) });
        }

        // 3. What you did that day.
        for (; next < ordered.size() && ordered[next].day == today; ++next)
        {
            const Event& event = ordered[next];
            const Cents realizedBefore = you.realized();
            const Cents otherBefore = other.realized();
            const Cents cashBefore = you.cash();
            Refusal refusal = Refusal::None;
            Cents earned = 0;   // by futures being closed
            const Cents reserved = depositFor(contracts(futures), current);
            if (const Buy* buy = std::get_if<Buy>(&event.action))
            {
                refusal = trade(you, other, current, buy->quantity, false, reserved, {}, 0);
            }
            else if (const Sell* sell = std::get_if<Sell>(&event.action))
            {
                refusal = trade(other, you, current, sell->quantity, true, 0,
                                writtenAt(options, current, today, jumpiness), contracts(futures));
            }
            else if (const Deposit* deposit = std::get_if<Deposit>(&event.action))
            {
                (deposit->toOther ? other : you).deposit(deposit->amount);
            }
            else if (const OpenOption* open = std::get_if<OpenOption>(&event.action))
            {
                refusal = openOption(result, event.id, *open, today);
            }
            else if (const OpenFuture* future = std::get_if<OpenFuture>(&event.action))
            {
                refusal = openFuture(result, event.id, *future, today);
            }
            else if (const CloseFuture* shut = std::get_if<CloseFuture>(&event.action))
            {
                // Each day's change is already paid, so closing moves no money.
                const auto held = std::ranges::find(futures, shut->future, &FutureHolding::id);
                if (held == futures.end()) refusal = Refusal::NotHeld;
                else
                {
                    earned = held->earned;
                    futures.erase(held);
                }
            }
            else
            {
                const CloseOption* close = std::get_if<CloseOption>(&event.action);
                const int id = close ? close->option : std::get<Exercise>(event.action).option;
                const auto held = std::ranges::find(options, id, &OptionHolding::id);
                if (held == options.end() || (!close && held->written))
                {
                    refusal = Refusal::NotHeld;
                }
                else
                {
                    const Cents each = close
                        ? optionValue(held->terms, today)
                        : intrinsicValue(held->terms.call, held->terms.strike, current);
                    const Cents money = held->quantity * each;
                    if (!close && money == 0) refusal = Refusal::Worthless;
                    else if (held->written && you.cash() < money) refusal = Refusal::BuyerCash;
                    else if (held->written && reserved > 0 && you.cash() - reserved < money)
                    {
                        refusal = Refusal::Reserved;
                    }
                    else
                    {
                        you.settle(held->written ? -money : money,
                                   held->written ? held->paid - money : money - held->paid);
                        options.erase(held);
                    }
                }
            }
            const bool stock = std::holds_alternative<Buy>(event.action)
                || std::holds_alternative<Sell>(event.action)
                || std::holds_alternative<Deposit>(event.action);
            result.outcomes.push_back({ event, refusal == Refusal::None, refusal, current,
                                        you.realized() - realizedBefore,
                                        other.realized() - otherBefore,
                                        you.cash(), you.shares(), other.cash(), other.shares(),
                                        std::holds_alternative<CloseFuture>(event.action) ? earned
                                        : stock ? 0 : you.cash() - cashBefore });
        }
    }
    result.setAside = depositFor(contracts(futures), price(std::clamp(day, 0, kDays - 1)));
    return result;
}

void Timeline::payFutures(Replay& replay, int today) const
{
    replay.futuresToday = 0;
    std::erase_if(replay.futures, [&](FutureHolding& f) {
        // Anything still here was opened on an earlier day.
        const Cents move = price(today) - price(today - 1);
        const Cents amount = (f.sold ? -move : move) * f.quantity;
        replay.portfolio.settle(amount, amount);
        replay.futuresToday += amount;
        f.earned += amount;
        if (f.expiry > today) return false;
        replay.futureEnds.push_back({ today, f, price(today) });
        return true;
    });
}

Refusal Timeline::openFuture(Replay& replay, int id, const OpenFuture& open, int today) const
{
    const int expiry = std::min(today + open.days, kDays - 1);
    if (expiry <= today) return Refusal::TooLate;

    const Cents current = price(today);
    const Portfolio& you = replay.portfolio;
    if (!covered(you.cash(), you.shares(), writtenAt(replay.options, current, today, settings_.jumpiness),
                 contracts(replay.futures) + open.quantity, current, true))
    {
        return Refusal::Margin;
    }
    replay.futures.push_back({ id, open.sold, open.quantity, today, expiry, current, 0 });
    return Refusal::None;
}

Refusal Timeline::openOption(Replay& replay, int id, const OpenOption& open, int today) const
{
    Portfolio& you = replay.portfolio;
    std::vector<OptionHolding>& options = replay.options;
    const std::int64_t futures = contracts(replay.futures);
    const int expiry = std::min(today + open.days, kMaxExpiry);
    if (expiry <= today) return Refusal::TooLate;

    const OptionHolding holding{ id, { open.call, open.strike, expiry }, open.written, open.quantity, today,
                                 open.quantity * premium(open.call, price(today), open.strike,
                                                         expiry - today, settings_.jumpiness) };
    Written written = writtenAt(options, price(today), today, settings_.jumpiness);
    Cents cash = you.cash();
    if (open.written)
    {
        cash += holding.paid;
        written.value += holding.paid;
        written.count += holding.quantity;
    }
    else
    {
        if (cash < holding.paid) return Refusal::BuyerCash;
        if (futures > 0 && cash - depositFor(futures, price(today)) < holding.paid) return Refusal::Reserved;
        cash -= holding.paid;
    }
    // Neither may leave what you owe under-backed.
    if (!covered(cash, you.shares(), written, futures, price(today), true)) return Refusal::Margin;

    you.settle(cash - you.cash(), 0);
    options.push_back(holding);
    return Refusal::None;
}

Cents Timeline::optionValue(const OptionTerms& terms, int day) const
{
    return premium(terms.call, price(day), terms.strike, terms.expiry - day, settings_.jumpiness);
}

MarginLines Timeline::marginLines(const Replay& replay, int day) const
{
    const Portfolio& you = replay.portfolio;
    const Cents now = price(day);
    // A move to another price pays out on the futures first.
    std::int64_t net = 0;
    for (const FutureHolding& f : replay.futures) net += f.sold ? -f.quantity : f.quantity;
    const auto safe = [&](Cents at) {
        return covered(you.cash() + net * (at - now), you.shares(),
                       writtenAt(replay.options, at, day, settings_.jumpiness), contracts(replay.futures), at,
                       false);
    };
    MarginLines lines;
    if (!safe(now)) return lines;

    // Halve the gap between a safe price and an unsafe one until they are neighbours.
    const auto search = [&](Cents good, Cents bad) -> Cents {
        if (safe(bad)) return 0;
        while (std::abs(bad - good) > 1)
        {
            const Cents middle = good + (bad - good) / 2;
            (safe(middle) ? good : bad) = middle;
        }
        return bad;
    };
    lines.above = search(now, kMaxPrice);
    lines.below = search(now, kMinPrice);
    return lines;
}

}  // namespace sim
