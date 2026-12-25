#include "timeline.hpp"

#include <algorithm>
#include <cstdlib>

#include "price_model.hpp"

namespace sim {

namespace {

// Shares go from seller to buyer and money the other way, all or nothing.
// A seller who may go short can sell more than they own.
Refusal trade(Portfolio& buyer, Portfolio& seller, Cents price, int quantity, bool sellerMayShort)
{
    if (buyer.cash() < price * quantity) return Refusal::BuyerCash;
    if (seller.shares() < quantity)
    {
        if (!sellerMayShort) return Refusal::SellerShares;
        // Would the lender accept the position this sale leaves behind?
        const Cents owed = (quantity - seller.shares()) * price;
        const Cents equity = seller.cash() + price * quantity - owed;
        if (equity * 100 < owed * Timeline::kOpenMarginPercent) return Refusal::Margin;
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
}

bool Timeline::restore(Settings settings, const std::vector<Cents>& prices,
                       const std::vector<Placed>& events)
{
    const auto within = [](auto value, auto low, auto high) { return value >= low && value <= high; };
    if (!within(settings.yourCash, Cents{ 0 }, Settings::kMaxCash)) return false;
    if (!within(settings.otherCash, Cents{ 0 }, Settings::kMaxCash)) return false;
    if (!within(settings.otherShares, std::int64_t{ 0 }, Settings::kMaxShares)) return false;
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
        else if (const Cents amount = std::get<Deposit>(placed.action).amount;
                 !within(amount, kDepositAmount, Settings::kMaxCash) || amount % kDepositAmount != 0)
        {
            return false;
        }
    }

    settings_ = settings;
    prices_ = prices;
    events_.clear();
    for (const Placed& placed : events) add(placed.day, placed.action);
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
    return std::erase_if(events_, [id](const Event& e) { return e.id == id; }) > 0;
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
    // force a short position to close.
    std::size_t next = 0;
    for (int today = 0; today <= std::min(day, kDays - 1); ++today)
    {
        const Cents current = price(today);

        // Checked before the day's trades, so they act on what is left afterwards.
        if (you.shares() < 0 && current >= marginCallPrice(you))
        {
            const std::int64_t owed = -you.shares();
            const Cents realizedBefore = you.realized();
            while (you.shares() < 0) you.forceCover(current);
            result.calls.push_back({ today, owed, current, you.realized() - realizedBefore, you.cash() });
        }

        for (; next < ordered.size() && ordered[next].day == today; ++next)
        {
            const Event& event = ordered[next];
            const Cents realizedBefore = you.realized();
            const Cents otherBefore = other.realized();
            Refusal refusal = Refusal::None;
            if (const Buy* buy = std::get_if<Buy>(&event.action))
            {
                refusal = trade(you, other, current, buy->quantity, false);
            }
            else if (const Sell* sell = std::get_if<Sell>(&event.action))
            {
                refusal = trade(other, you, current, sell->quantity, true);
            }
            else
            {
                const Deposit& deposit = std::get<Deposit>(event.action);
                (deposit.toOther ? other : you).deposit(deposit.amount);
            }
            result.outcomes.push_back({ event, refusal == Refusal::None, refusal, current,
                                        you.realized() - realizedBefore,
                                        other.realized() - otherBefore,
                                        you.cash(), you.shares(), other.cash(), other.shares() });
        }
    }
    return result;
}

}  // namespace sim
