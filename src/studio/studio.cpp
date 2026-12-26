#include "studio.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <variant>

#include "raylib.h"

namespace studio {
namespace {

constexpr float kSecondsPerDay = 0.6f;

// Looking across the island from behind each trader, or down on both.
constexpr render::Viewpoint kViews[] = {
    { 0.79f, 0.85f, 23.0f, { 0.3f, 0.3f, 0.3f } },     // overview, high enough to see past the market
    { -0.79f, 0.64f, 20.0f, { -2.2f, 0.3f, 2.2f } },   // you
    { 2.36f, 0.64f, 20.0f, { 2.2f, 0.3f, -2.2f } },    // Sam
};

// The opening of the option a later event refers to, with its quantity.
const sim::OpenOption* openingOf(const sim::Replay& replay, int id)
{
    for (const sim::Outcome& o : replay.outcomes)
    {
        if (o.event.id == id) return std::get_if<sim::OpenOption>(&o.event.action);
    }
    return nullptr;
}

std::vector<render::Ticket> ticketsOf(const std::vector<sim::OptionHolding>& options)
{
    std::vector<render::Ticket> result;
    for (const sim::OptionHolding& o : options)
    {
        for (int i = 0; i < o.quantity; ++i) result.push_back({ o.terms.call, o.written });
    }
    return result;
}

std::string describe(int quantity, bool call, sim::Cents strike)
{
    return std::to_string(quantity) + " x " + sim::formatDollars(strike) + (call ? " call" : " put");
}

std::string signedDollars(sim::Cents amount)
{
    return (amount > 0 ? "+" : "") + sim::formatDollars(amount);
}

std::string futuresName(int quantity)
{
    return std::to_string(quantity) + (quantity > 1 ? " futures" : " future");
}

render::Holdings yours(const sim::Replay& replay)
{
    return { replay.portfolio.cash(), replay.portfolio.shares(), ticketsOf(replay.options), replay.setAside };
}

// Plays opening or closing futures: only the deposit moves.
void animateFutures(Studio& s, const sim::Outcome& o)
{
    const sim::Replay now = s.timeline.replay(o.event.day);
    const auto* open = std::get_if<sim::OpenFuture>(&o.event.action);
    const bool opening = open != nullptr;
    if (!opening)
    {
        const int id = std::get<sim::CloseFuture>(o.event.action).future;
        for (const sim::Outcome& other : now.outcomes)
        {
            if (other.event.id == id) open = std::get_if<sim::OpenFuture>(&other.event.action);
        }
    }
    if (!open) return;
    const sim::Cents deposit = (o.price * open->quantity * sim::Timeline::kFuturesDepositPercent + 99) / 100;
    const std::string message = opening
        ? (open->sold ? "Sold " : "Bought ") + futuresName(open->quantity)
        : "Closed " + futuresName(open->quantity) + " " + signedDollars(o.amount);
    s.scene.onFutures({ 0, opening ? deposit : -deposit, message, yours(now) });
}

// Plays the day's payment between you and the exchange.
void animatePayment(Studio& s)
{
    const sim::Replay replay = s.timeline.replay(s.day);
    if (replay.futuresToday == 0) return;
    s.scene.onFutures({ replay.futuresToday, 0, signedDollars(replay.futuresToday) + " today", yours(replay), true });
}

// Plays one of your option actions.
void animateOption(Studio& s, const sim::Outcome& o)
{
    const sim::Replay now = s.timeline.replay(o.event.day);
    const auto* open = std::get_if<sim::OpenOption>(&o.event.action);
    const bool opening = open != nullptr;
    std::string message;
    if (opening)
    {
        message = (open->written ? "Sold " : "Bought ") + describe(open->quantity, open->call, open->strike);
    }
    else
    {
        const auto* close = std::get_if<sim::CloseOption>(&o.event.action);
        open = openingOf(now, close ? close->option : std::get<sim::Exercise>(o.event.action).option);
        if (!open) return;
        message = close ? (open->written ? "Bought back " : "Sold back ") : "Exercised ";
        message += describe(open->quantity, open->call, open->strike);
    }
    const std::vector<render::Ticket> moved(static_cast<std::size_t>(open->quantity),
                                            { open->call, open->written });
    s.scene.onOption({ moved, opening, o.amount, message,
                       { o.cashAfter, o.sharesAfter, ticketsOf(now.options) } });
}

void animate(Studio& s, const sim::Outcome& o)
{
    using Scene = render::ExchangeScene;
    if (!o.applied) return;
    const render::Holdings you{ o.cashAfter, o.sharesAfter };
    const render::Holdings sam{ o.otherCashAfter, o.otherSharesAfter };
    if (const auto* buy = std::get_if<sim::Buy>(&o.event.action))
    {
        s.scene.onTrade({ Scene::kYou, o.price * buy->quantity, buy->quantity, o.otherGain, o.gain, you, sam });
    }
    else if (const auto* sell = std::get_if<sim::Sell>(&o.event.action))
    {
        s.scene.onTrade({ Scene::kSam, o.price * sell->quantity, sell->quantity, o.gain, o.otherGain, sam, you });
    }
    else if (const auto* deposit = std::get_if<sim::Deposit>(&o.event.action))
    {
        s.scene.onDeposit(deposit->toOther ? Scene::kSam : Scene::kYou, deposit->amount,
                          deposit->toOther ? sam.cash : you.cash);
    }
    else if (std::holds_alternative<sim::OpenFuture>(o.event.action)
             || std::holds_alternative<sim::CloseFuture>(o.event.action))
    {
        animateFutures(s, o);
    }
    else
    {
        animateOption(s, o);
    }
}

// True when something happens by itself today: options or futures running out, or a margin call.
bool newsToday(const Studio& s)
{
    const sim::Replay replay = s.timeline.replay(s.day);
    const auto today = [&](const auto& item) { return item.day == s.day; };
    return std::ranges::any_of(replay.calls, today) || std::ranges::any_of(replay.settlements, today)
           || std::ranges::any_of(replay.futureEnds, today);
}

void animateNews(Studio& s)
{
    const sim::Replay replay = s.timeline.replay(s.day);
    const std::vector<render::Ticket> held = ticketsOf(replay.options);
    const sim::Cents aside = replay.setAside;
    const sim::Cents asideBefore = s.day > 0 ? s.timeline.replay(s.day - 1).setAside : 0;
    for (const sim::FutureEnd& end : replay.futureEnds)
    {
        if (end.day != s.day) continue;
        const std::string message = futuresName(end.future.quantity) + " ended " + signedDollars(end.future.earned);
        const sim::Cents deposit =
            (end.price * end.future.quantity * sim::Timeline::kFuturesDepositPercent + 99) / 100;
        s.scene.onFutures({ 0, -deposit, message, yours(replay) });
    }
    for (const sim::Settlement& end : replay.settlements)
    {
        if (end.day != s.day) continue;
        const sim::OptionHolding& o = end.option;
        std::string message = describe(o.quantity, o.terms.call, o.terms.strike);
        message += end.amount == 0 ? " expired worthless" : o.written ? " was exercised" : " paid out";
        const std::vector<render::Ticket> gone(static_cast<std::size_t>(o.quantity),
                                               { o.terms.call, o.written });
        s.scene.onOption({ gone, false, end.amount, message, { end.cashAfter, 0, held, aside } });
    }
    for (const sim::MarginCall& call : replay.calls)
    {
        if (call.day != s.day) continue;
        // What the written options were, from the day before.
        std::vector<render::Ticket> lost;
        sim::Cents optionCost = call.cost - call.shares * call.price;
        if (call.options > 0 && s.day > 0)
        {
            for (const sim::OptionHolding& o : s.timeline.replay(s.day - 1).options)
            {
                if (!o.written || o.terms.expiry < s.day) continue;
                for (int i = 0; i < o.quantity; ++i) lost.push_back({ o.terms.call, true });
            }
        }
        s.scene.onForcedCover({ render::ExchangeScene::kYou, (int)call.shares, call.shares * call.price,
                                call.gain, { call.cashAfter, 0, held, aside }, lost, optionCost, call.futures,
                                call.futures > 0 ? asideBefore : 0 });
    }
}

// After the price is edited: play the news the moment it starts to apply.
void priceEdited(Studio& s, bool newsBefore)
{
    const bool newsNow = newsToday(s);
    if (newsNow && !newsBefore) animateNews(s);
    else if (!newsNow && newsBefore) s.scene.reset();
}

// Call after anything that changes what the world shows.
void changed(Studio& s)
{
    ++s.version;
}

}  // namespace

Studio::Studio()
{
    camera.leftOrbits = true;   // the page's controls are outside the 3D window
    camera.frame(kViews[0].target.y, kViews[0].distance);
    camera.flyTo(kViews[0]);
}

void goTo(Studio& s, int day, bool mayAnimate)
{
    day = std::clamp(day, 0, sim::Timeline::kDays - 1);
    if (day == s.day) return;

    const bool nextDay = mayAnimate && day == s.day + 1;
    s.day = day;
    changed(s);
    if (!nextDay)
    {
        s.scene.reset();
        animateNews(s);   // jumping straight to such a day still shows it
        return;
    }
    animatePayment(s);    // these happen before the day's trades
    animateNews(s);
    for (const sim::Outcome& o : s.timeline.replay(day).outcomes)
    {
        if (o.event.day == day) animate(s, o);
    }
}

void togglePlay(Studio& s)
{
    s.playing = !s.playing;
    s.dayTimer = 0.0f;
    if (s.playing && s.day == sim::Timeline::kDays - 1) goTo(s, 0);   // play again
    changed(s);
}

void setPerspective(Studio& s, Perspective perspective)
{
    s.perspective = perspective;
    render::Viewpoint view = kViews[static_cast<int>(perspective)];
    // Step back and look higher when there is a mountain to fit in.
    view.distance += s.framedHeight * 1.7f;
    view.target.y += s.framedHeight * 0.45f;
    s.camera.flyTo(view);
}

bool act(Studio& s, sim::Action action)
{
    s.timeline.add(s.day, action);
    // It is the last outcome: latest day so far, and added after the others.
    const sim::Outcome outcome = s.timeline.replay(s.day).outcomes.back();
    if (!outcome.applied)
    {
        s.timeline.undo();
        return false;
    }
    // Deposits can join an earlier entry, so rain only what was just added.
    if (const auto* added = std::get_if<sim::Deposit>(&action))
    {
        using Scene = render::ExchangeScene;
        s.scene.onDeposit(added->toOther ? Scene::kSam : Scene::kYou, added->amount,
                          added->toOther ? outcome.otherCashAfter : outcome.cashAfter);
    }
    else
    {
        animate(s, outcome);
    }
    changed(s);
    return true;
}

void undo(Studio& s)
{
    if (!s.timeline.undo()) return;
    s.scene.reset();
    changed(s);
}

void removeEvent(Studio& s, int id)
{
    if (!s.timeline.remove(id)) return;
    s.scene.reset();
    changed(s);
}

void reset(Studio& s)
{
    s.seed = 42;
    s.shape = sim::Shape::Random;
    s.timeline = sim::Timeline{ s.seed };
    s.beforeDrag.reset();
    s.day = 0;
    s.playing = false;
    s.scene.reset();
    changed(s);
}

void newCurve(Studio& s)
{
    s.timeline.regenerate(++s.seed, s.shape);   // your trades stay, and are recalculated
    changed(s);
}

void setShape(Studio& s, sim::Shape shape)
{
    s.shape = shape;
    s.timeline.regenerate(s.seed, shape);
    s.scene.reset();
    changed(s);
}

void setSettings(Studio& s, sim::Settings settings)
{
    s.timeline.setSettings(settings);
    s.scene.reset();
    changed(s);
}

void setSpeed(Studio& s, float speed)
{
    s.speed = std::clamp(speed, 0.25f, 8.0f);
    changed(s);
}

bool restore(Studio& s, sim::Settings settings, const std::vector<sim::Cents>& prices,
             const std::vector<sim::Placed>& events)
{
    if (!s.timeline.restore(settings, prices, events)) return false;
    s.beforeDrag.reset();
    s.day = 0;
    s.playing = false;
    s.scene.reset();
    changed(s);
    return true;
}

void beginDrag(Studio& s)
{
    s.beforeDrag = s.timeline;
}

void dragPrice(Studio& s, int day, sim::Cents price, int radius)
{
    if (!s.beforeDrag || day < 0 || day >= sim::Timeline::kDays) return;
    const bool newsBefore = newsToday(s);
    s.timeline = *s.beforeDrag;
    s.timeline.nudge(day, price - s.timeline.price(day), std::clamp(radius, 0, 40));
    priceEdited(s, newsBefore);
    changed(s);
}

void paint(Studio& s, int fromDay, sim::Cents fromPrice, int toDay, sim::Cents toPrice)
{
    const bool newsBefore = newsToday(s);
    s.timeline.paint(fromDay, fromPrice, toDay, toPrice);
    priceEdited(s, newsBefore);
    changed(s);
}

void setTheme(Studio& s, int theme)
{
    s.scene.setTheme(theme);
}

void endDrag(Studio& s)
{
    s.beforeDrag.reset();
}

void update(Studio& s)
{
    // Reframe only when the height changes, so the camera otherwise stays where you put it.
    const sim::Replay now = s.timeline.replay(s.day);
    const float height = std::max(render::ExchangeScene::mountainHeight(now.portfolio.cash()),
                                  render::ExchangeScene::mountainHeight(now.other.cash()));
    const float extra = std::max(0.0f, height - 2.5f);
    if (std::abs(extra - s.framedHeight) > 0.7f || (extra == 0.0f && s.framedHeight > 0.0f))
    {
        s.framedHeight = extra;
        setPerspective(s, s.perspective);
    }
    s.camera.update();
    if (s.playing)
    {
        s.dayTimer += std::min(GetFrameTime(), 0.25f) * s.speed;
        if (s.dayTimer >= kSecondsPerDay)
        {
            s.dayTimer -= kSecondsPerDay;
            goTo(s, s.day + 1);
            s.playing = s.day < sim::Timeline::kDays - 1;
            changed(s);
        }
    }
    s.scene.update(GetFrameTime());
}

void drawWorld(Studio& s)
{
    const sim::Replay replay = s.timeline.replay(s.day);
    const render::Holdings traders[2] = {
        yours(replay),
        { replay.other.cash(), replay.other.shares() },
    };
    const sim::Cents price = s.timeline.price(s.day);
    const sim::Cents change = s.day > 0 ? price - s.timeline.price(s.day - 1) : 0;

    BeginMode3D(s.camera.camera());
    s.scene.draw3D(traders);
    EndMode3D();

    s.scene.drawLabels(s.camera.camera(), price, change, traders);
}

}  // namespace studio
