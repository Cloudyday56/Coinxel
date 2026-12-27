// Web entry point. C++ owns the world and draws it; the HTML page calls the
// functions bound at the bottom of this file.
#include <algorithm>
#include <cmath>
#include <string>
#include <variant>

#include <emscripten/bind.h>
#include <emscripten/emscripten.h>
#include <emscripten/val.h>

#include "raylib.h"

#include "calendar.hpp"
#include "render/text.hpp"
#include "studio/studio.hpp"

using emscripten::val;

// Small JavaScript functions callable from C++.
// The part of the page the 3D world fills: everything above the chart.
EM_JS(int, stageWidth, (), { return document.getElementById("stage").clientWidth; });
EM_JS(int, stageHeight, (), { return document.getElementById("stage").clientHeight; });

namespace {

studio::Studio* world = nullptr;   // created once in main, lives as long as the page

void frame()
{
    // Keep the canvas the same size as its space on the page.
    if (stageWidth() != GetScreenWidth() || stageHeight() != GetScreenHeight())
    {
        SetWindowSize(stageWidth(), stageHeight());
    }
    studio::update(*world);
    BeginDrawing();
    ClearBackground(BLACK);
    world->scene.drawBackground();
    studio::drawWorld(*world);
    EndDrawing();
}

// JavaScript numbers are doubles, which hold these whole cent amounts exactly.
double number(sim::Cents value)
{
    return static_cast<double>(value);
}

unsigned version()
{
    return world->version;
}

val dates()
{
    val result = val::array();
    for (int day = 0; day < sim::Timeline::kDays; ++day)
    {
        result.call<void>("push", sim::tradingDate(day));
    }
    return result;
}

// What your open options are worth to you, and what you would gain closing them.
struct OptionTotals
{
    sim::Cents value = 0;        // owned minus written
    sim::Cents unrealized = 0;
};

// One trader's numbers, at the current price.
val account(const sim::Portfolio& p, sim::Cents price, OptionTotals options, sim::MarginLines lines,
            sim::Cents setAside = 0, sim::Cents futuresToday = 0)
{
    val result = val::object();
    result.set("cash", number(p.cash()));
    result.set("shares", number(p.shares()));
    result.set("averageCost", number(p.averageCost()));
    result.set("unrealized", number(p.unrealized(price) + options.unrealized));
    result.set("realized", number(p.realized()));
    result.set("totalProfit", number(p.totalProfit(price) + options.value));
    result.set("deposited", number(p.deposited()));
    result.set("optionValue", number(options.value));
    result.set("setAside", number(setAside));
    result.set("futuresToday", number(futuresToday));
    result.set("marginAbove", number(lines.above));   // 0 when there is no such price
    result.set("marginBelow", number(lines.below));
    return result;
}

const char* refusalName(sim::Refusal refusal)
{
    const char* names[] = { "", "cash", "shares", "margin", "late", "gone", "worthless", "reserved" };
    return names[static_cast<int>(refusal)];
}

// A snapshot of everything the page shows.
val state()
{
    const sim::Timeline& timeline = world->timeline;
    const sim::Replay now = timeline.replay(world->day);
    const sim::Cents price = timeline.price(world->day);

    val prices = val::array();
    for (int day = 0; day < sim::Timeline::kDays; ++day)
    {
        prices.call<void>("push", number(timeline.price(day)));
    }

    // The whole timeline, including what has not happened yet on this day.
    const sim::Replay all = timeline.replay(sim::Timeline::kDays - 1);
    val calls = val::array();
    for (const sim::MarginCall& c : all.calls)
    {
        val call = val::object();
        call.set("day", c.day);
        call.set("shares", number(c.shares));
        call.set("options", c.options);
        call.set("futures", c.futures);
        call.set("price", number(c.price));
        call.set("cost", number(c.cost));
        call.set("gain", number(c.gain));
        calls.call<void>("push", call);
    }

    val settlements = val::array();
    for (const sim::Settlement& end : all.settlements)
    {
        val item = val::object();
        item.set("day", end.day);
        item.set("call", end.option.terms.call);
        item.set("written", end.option.written);
        item.set("strike", number(end.option.terms.strike));
        item.set("quantity", end.option.quantity);
        item.set("price", number(end.price));
        item.set("amount", number(end.amount));
        item.set("gain", number(end.gain));
        settlements.call<void>("push", item);
    }

    // The options still open today.
    val options = val::array();
    OptionTotals totals;
    for (const sim::OptionHolding& o : now.options)
    {
        const sim::Cents value = o.quantity * timeline.optionValue(o.terms, world->day);
        totals.value += o.written ? -value : value;
        totals.unrealized += o.written ? o.paid - value : value - o.paid;

        val item = val::object();
        item.set("id", o.id);
        item.set("call", o.terms.call);
        item.set("written", o.written);
        item.set("strike", number(o.terms.strike));
        item.set("opened", o.opened);
        item.set("expiry", o.terms.expiry);
        item.set("quantity", o.quantity);
        item.set("paid", number(o.paid));
        item.set("value", number(value));
        item.set("payout", number(o.quantity * sim::intrinsicValue(o.terms.call, o.terms.strike, price)));
        options.call<void>("push", item);
    }

    // The futures still open today, and those that reach their last day.
    val futures = val::array();
    for (const sim::FutureHolding& f : now.futures)
    {
        val item = val::object();
        item.set("id", f.id);
        item.set("sold", f.sold);
        item.set("quantity", f.quantity);
        item.set("opened", f.opened);
        item.set("expiry", f.expiry);
        item.set("entry", number(f.entry));
        item.set("earned", number(f.earned));
        futures.call<void>("push", item);
    }
    val futureEnds = val::array();
    for (const sim::FutureEnd& end : all.futureEnds)
    {
        val item = val::object();
        item.set("day", end.day);
        item.set("sold", end.future.sold);
        item.set("quantity", end.future.quantity);
        item.set("earned", number(end.future.earned));
        futureEnds.call<void>("push", item);
    }

    val events = val::array();
    for (const sim::Outcome& o : all.outcomes)
    {
        val event = val::object();
        event.set("id", o.event.id);
        event.set("day", o.event.day);
        event.set("applied", o.applied);
        event.set("sharesAfter", number(o.sharesAfter));   // yours; negative when short
        event.set("price", number(o.price));
        event.set("gain", number(o.gain));
        event.set("otherGain", number(o.otherGain));
        event.set("amount", number(o.amount));
        event.set("refusal", std::string(refusalName(o.refusal)));

        const auto* added = std::get_if<sim::Deposit>(&o.event.action);
        event.set("toSam", added != nullptr && added->toOther);
        std::string type = "deposit";
        int quantity = 0;
        int ref = 0;   // the opening, for later actions on an option
        const sim::OpenOption* open = std::get_if<sim::OpenOption>(&o.event.action);
        if (const auto* buy = std::get_if<sim::Buy>(&o.event.action))
        {
            type = "buy";
            quantity = buy->quantity;
        }
        else if (const auto* sell = std::get_if<sim::Sell>(&o.event.action))
        {
            type = "sell";
            quantity = sell->quantity;
        }
        else if (added)
        {
            quantity = static_cast<int>(added->amount / studio::kDeposit);   // thousands
        }
        else if (open)
        {
            type = "option";
        }
        else if (std::holds_alternative<sim::OpenFuture>(o.event.action)
                 || std::holds_alternative<sim::CloseFuture>(o.event.action))
        {
            const sim::OpenFuture* future = std::get_if<sim::OpenFuture>(&o.event.action);
            type = future ? "future" : "closeFuture";
            if (!future)
            {
                ref = std::get<sim::CloseFuture>(o.event.action).future;
                for (const sim::Outcome& other : all.outcomes)
                {
                    if (other.event.id == ref) future = std::get_if<sim::OpenFuture>(&other.event.action);
                }
            }
            if (future)
            {
                quantity = future->quantity;
                event.set("sold", future->sold);
                event.set("days", future->days);
            }
        }
        else
        {
            const auto* close = std::get_if<sim::CloseOption>(&o.event.action);
            type = close ? "close" : "exercise";
            ref = close ? close->option : std::get<sim::Exercise>(o.event.action).option;
            for (const sim::Outcome& other : all.outcomes)
            {
                if (other.event.id == ref) open = std::get_if<sim::OpenOption>(&other.event.action);
            }
        }
        if (open)
        {
            quantity = open->quantity;
            event.set("call", open->call);
            event.set("written", open->written);
            event.set("strike", number(open->strike));
            event.set("days", open->days);
        }
        event.set("type", type);
        event.set("quantity", quantity);
        event.set("ref", ref);
        events.call<void>("push", event);
    }

    val result = val::object();
    result.set("day", world->day);
    result.set("playing", world->playing);
    result.set("speed", world->speed);
    result.set("shape", static_cast<int>(world->shape));
    result.set("yourCash", number(timeline.settings().yourCash));
    result.set("samCash", number(timeline.settings().otherCash));
    result.set("samShares", number(timeline.settings().otherShares));
    result.set("jumpiness", timeline.settings().jumpiness);
    result.set("price", number(price));
    val traders = val::array();   // you, then Sam
    traders.call<void>("push", account(now.portfolio, price, totals, timeline.marginLines(now, world->day),
                                       now.setAside, now.futuresToday));
    traders.call<void>("push", account(now.other, price, {}, {}));
    result.set("traders", traders);
    result.set("prices", prices);
    result.set("events", events);
    result.set("calls", calls);
    result.set("options", options);
    result.set("settlements", settlements);
    result.set("futures", futures);
    result.set("futureEnds", futureEnds);
    return result;
}

// True if a number from the page is a whole number in this range.
bool whole(double value, double low, double high)
{
    return value >= low && value <= high && value == std::floor(value);   // false for NaN
}

bool validQuantity(int quantity)
{
    return quantity >= 1 && quantity <= studio::kMaxQuantity;
}

bool buy(int quantity)
{
    return validQuantity(quantity) && studio::act(*world, sim::Buy{ quantity });
}

bool sell(int quantity)
{
    return validQuantity(quantity) && studio::act(*world, sim::Sell{ quantity });
}

void deposit(bool toSam, int thousands)
{
    if (thousands >= 1 && thousands <= 10) studio::act(*world, sim::Deposit{ thousands * studio::kDeposit, toSam });
}
// Why an action would be refused today, or "" if it would work. Nothing changes.
std::string refusalFor(const sim::Action& action)
{
    sim::Timeline trial = world->timeline;
    trial.add(world->day, action);
    return refusalName(trial.replay(world->day).outcomes.back().refusal);
}

std::string checkTrade(bool isSell, int quantity)
{
    if (!validQuantity(quantity)) return "shares";
    if (isSell) return refusalFor(sim::Sell{ quantity });
    return refusalFor(sim::Buy{ quantity });
}

bool validOption(double strike, int days, int quantity)
{
    return whole(strike, sim::Timeline::kMinPrice, sim::Timeline::kMaxPrice) && days >= 1
           && days <= sim::Timeline::kMaxOptionDays && validQuantity(quantity);
}

// The premium for one option opened today, when it would expire, and any refusal.
val quote(bool call, bool written, double strike, int days, int quantity)
{
    val result = val::object();
    if (!validOption(strike, days, quantity)) return val::null();
    const int expiry = std::min(world->day + days, sim::Timeline::kMaxExpiry);
    const auto cents = static_cast<sim::Cents>(strike);
    result.set("expiry", expiry);
    result.set("premium", number(world->timeline.optionValue({ call, cents, std::max(expiry, world->day) },
                                                             world->day)));
    result.set("refusal", refusalFor(sim::OpenOption{ call, written, cents, days, quantity }));
    return result;
}

bool openOption(bool call, bool written, double strike, int days, int quantity)
{
    return validOption(strike, days, quantity)
           && studio::act(*world, sim::OpenOption{ call, written, static_cast<sim::Cents>(strike), days, quantity });
}

bool closeOption(int id) { return studio::act(*world, sim::CloseOption{ id }); }
bool exercise(int id) { return studio::act(*world, sim::Exercise{ id }); }

bool validFuture(int days, int quantity)
{
    return days >= 1 && days <= sim::Timeline::kMaxOptionDays && validQuantity(quantity);
}

// What opening futures today would control and set aside, and any refusal.
val quoteFuture(bool sold, int days, int quantity)
{
    if (!validFuture(days, quantity)) return val::null();
    const sim::Cents controls = world->timeline.price(world->day) * quantity;
    val result = val::object();
    result.set("expiry", std::min(world->day + days, sim::Timeline::kDays - 1));
    result.set("controls", number(controls));
    result.set("deposit", number((controls * sim::Timeline::kFuturesDepositPercent + 99) / 100));
    result.set("refusal", refusalFor(sim::OpenFuture{ sold, days, quantity }));
    return result;
}

bool openFuture(bool sold, int days, int quantity)
{
    return validFuture(days, quantity) && studio::act(*world, sim::OpenFuture{ sold, days, quantity });
}

bool closeFuture(int id) { return studio::act(*world, sim::CloseFuture{ id }); }

void setView(int view) { studio::setPerspective(*world, static_cast<studio::Perspective>(view)); }
void setDay(int day) { world->playing = false; studio::goTo(*world, day, false); }
void step(int days) { world->playing = false; studio::goTo(*world, world->day + days); }
void togglePlay() { studio::togglePlay(*world); }
void undo() { studio::undo(*world); }
void removeEvent(int id) { studio::removeEvent(*world, id); }
void reset() { studio::reset(*world); }
void newCurve() { studio::newCurve(*world); }
void setShape(int shape)
{
    if (shape >= 0 && shape < sim::kShapeCount) studio::setShape(*world, static_cast<sim::Shape>(shape));
}
void setSpeed(double speed) { studio::setSpeed(*world, static_cast<float>(speed)); }
void setSettings(double yourCash, double samCash, double samShares, double jumpiness)
{
    if (!whole(yourCash, 0, 1e12) || !whole(samCash, 0, 1e12) || !whole(samShares, 0, 1e9)) return;
    if (!whole(jumpiness, 0, 1000)) return;
    studio::setSettings(*world, { static_cast<sim::Cents>(yourCash), static_cast<sim::Cents>(samCash),
                                  static_cast<std::int64_t>(samShares), static_cast<int>(jumpiness) });
}

// Loads a shared world. settings: your cash, Sam's cash, Sam's shares, jumpiness.
// events: seven numbers each: day, kind, quantity, flags, strike, days, and the
// position of the option a later action refers to.
bool load(val settingsList, val priceList, val eventList)
{
    constexpr std::size_t kFields = 7;
    const auto s = emscripten::convertJSArrayToNumberVector<double>(settingsList);
    const auto p = emscripten::convertJSArrayToNumberVector<double>(priceList);
    const auto e = emscripten::convertJSArrayToNumberVector<double>(eventList);
    if (s.size() != 4 || e.size() % kFields != 0 || e.size() > kFields * sim::Timeline::kMaxEvents) return false;
    if (!whole(s[0], 0, 1e12) || !whole(s[1], 0, 1e12) || !whole(s[2], 0, 1e9) || !whole(s[3], 0, 1000))
    {
        return false;
    }

    std::vector<sim::Cents> prices;
    for (double value : p)
    {
        if (!whole(value, 0, 1e12)) return false;
        prices.push_back(static_cast<sim::Cents>(value));
    }
    std::vector<sim::Placed> events;
    for (std::size_t i = 0; i < e.size(); i += kFields)
    {
        for (std::size_t field = 0; field < kFields; ++field)
        {
            if (!whole(e[i + field], 0, field == 4 ? 1e12 : 1e6)) return false;
        }
        const int day = static_cast<int>(e[i]);
        const int kind = static_cast<int>(e[i + 1]);
        const int quantity = static_cast<int>(e[i + 2]);
        const int flags = static_cast<int>(e[i + 3]);
        const int ref = static_cast<int>(e[i + 6]);
        if (kind == 0) events.push_back({ day, sim::Buy{ quantity } });
        else if (kind == 1) events.push_back({ day, sim::Sell{ quantity } });
        // For money added, quantity counts thousands; older links say 0, meaning one.
        else if (kind == 2)
        {
            events.push_back({ day, sim::Deposit{ std::max(quantity, 1) * studio::kDeposit, flags != 0 } });
        }
        else if (kind == 3)
        {
            events.push_back({ day, sim::OpenOption{ (flags & 1) != 0, (flags & 2) != 0,
                                                     static_cast<sim::Cents>(e[i + 4]),
                                                     static_cast<int>(e[i + 5]), quantity } });
        }
        else if (kind == 4) events.push_back({ day, sim::CloseOption{ ref } });
        else if (kind == 5) events.push_back({ day, sim::Exercise{ ref } });
        else if (kind == 6)
        {
            events.push_back({ day, sim::OpenFuture{ (flags & 1) != 0, static_cast<int>(e[i + 5]), quantity } });
        }
        else if (kind == 7) events.push_back({ day, sim::CloseFuture{ ref } });
        else return false;
    }
    return studio::restore(*world,
                           { static_cast<sim::Cents>(s[0]), static_cast<sim::Cents>(s[1]),
                             static_cast<std::int64_t>(s[2]), static_cast<int>(s[3]) },
                           prices, events);
}
void beginDrag() { studio::beginDrag(*world); }
void endDrag() { studio::endDrag(*world); }
void setTheme(int theme) { studio::setTheme(*world, theme); }
void paint(int fromDay, double fromCents, int toDay, double toCents)
{
    if (!whole(fromCents, 0, 1e12) || !whole(toCents, 0, 1e12)) return;
    studio::paint(*world, fromDay, static_cast<sim::Cents>(fromCents), toDay, static_cast<sim::Cents>(toCents));
}
void dragPrice(int day, double cents, int radius)
{
    studio::dragPrice(*world, day, static_cast<sim::Cents>(cents), radius);
}

// Which stall is at this point of the canvas: "options", "futures" or "".
std::string stallAt(double x, double y)
{
    const Ray ray = GetScreenToWorldRay({ static_cast<float>(x), static_cast<float>(y) }, world->camera.camera());
    switch (render::ExchangeScene::stallAt(ray))
    {
        case render::ExchangeScene::Stall::Options: return "options";
        case render::ExchangeScene::Stall::Futures: return "futures";
        default: return "";
    }
}

}  // namespace

// embind: makes these C++ functions callable from JavaScript.
EMSCRIPTEN_BINDINGS(coinxel)
{
    emscripten::function("version", &version);
    emscripten::function("dates", &dates);
    emscripten::function("state", &state);
    emscripten::function("buy", &buy);
    emscripten::function("sell", &sell);
    emscripten::function("deposit", &deposit);
    emscripten::function("setView", &setView);
    emscripten::function("checkTrade", &checkTrade);
    emscripten::function("quote", &quote);
    emscripten::function("openOption", &openOption);
    emscripten::function("closeOption", &closeOption);
    emscripten::function("exercise", &exercise);
    emscripten::function("quoteFuture", &quoteFuture);
    emscripten::function("openFuture", &openFuture);
    emscripten::function("closeFuture", &closeFuture);
    emscripten::function("setDay", &setDay);
    emscripten::function("step", &step);
    emscripten::function("togglePlay", &togglePlay);
    emscripten::function("undo", &undo);
    emscripten::function("removeEvent", &removeEvent);
    emscripten::function("reset", &reset);
    emscripten::function("newCurve", &newCurve);
    emscripten::function("setShape", &setShape);
    emscripten::function("setSpeed", &setSpeed);
    emscripten::function("setSettings", &setSettings);
    emscripten::function("load", &load);
    emscripten::function("beginDrag", &beginDrag);
    emscripten::function("dragPrice", &dragPrice);
    emscripten::function("endDrag", &endDrag);
    emscripten::function("setTheme", &setTheme);
    emscripten::function("stallAt", &stallAt);
    emscripten::function("paint", &paint);
}

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(stageWidth(), stageHeight(), "Coinxel");
    render::loadFont();

    static studio::Studio instance;
    world = &instance;
    emscripten_set_main_loop(frame, 0, false);   // 0 = the browser's refresh rate
}
