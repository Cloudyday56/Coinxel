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

// One trader's numbers, at the current price.
val account(const sim::Portfolio& p, sim::Cents price)
{
    val result = val::object();
    result.set("cash", number(p.cash()));
    result.set("shares", number(p.shares()));
    result.set("averageCost", number(p.averageCost()));
    result.set("unrealized", number(p.unrealized(price)));
    result.set("realized", number(p.realized()));
    result.set("totalProfit", number(p.totalProfit(price)));
    result.set("deposited", number(p.deposited()));
    result.set("marginLine", number(sim::marginCallPrice(p)));   // 0 when not short
    return result;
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
        call.set("price", number(c.price));
        call.set("gain", number(c.gain));
        calls.call<void>("push", call);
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
        const char* refusal = o.refusal == sim::Refusal::BuyerCash      ? "cash"
                              : o.refusal == sim::Refusal::SellerShares ? "shares"
                              : o.refusal == sim::Refusal::Margin       ? "margin"
                                                                        : "";
        event.set("refusal", std::string(refusal));
        const auto* added = std::get_if<sim::Deposit>(&o.event.action);
        event.set("toSam", added != nullptr && added->toOther);
        if (const auto* buy = std::get_if<sim::Buy>(&o.event.action))
        {
            event.set("type", std::string("buy"));
            event.set("quantity", buy->quantity);
        }
        else if (const auto* sell = std::get_if<sim::Sell>(&o.event.action))
        {
            event.set("type", std::string("sell"));
            event.set("quantity", sell->quantity);
        }
        else
        {
            event.set("type", std::string("deposit"));
            event.set("quantity", static_cast<int>(added->amount / studio::kDeposit));   // thousands
        }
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
    result.set("price", number(price));
    val traders = val::array();   // you, then Sam
    traders.call<void>("push", account(now.portfolio, price));
    traders.call<void>("push", account(now.other, price));
    result.set("traders", traders);
    result.set("prices", prices);
    result.set("events", events);
    result.set("calls", calls);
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
void setSettings(double yourCash, double samCash, double samShares)
{
    if (!whole(yourCash, 0, 1e12) || !whole(samCash, 0, 1e12) || !whole(samShares, 0, 1e9)) return;
    studio::setSettings(*world, { static_cast<sim::Cents>(yourCash), static_cast<sim::Cents>(samCash),
                                  static_cast<std::int64_t>(samShares) });
}

// Loads a shared world. settings: your cash, Sam's cash, Sam's shares.
// events: four numbers each: day, kind (0 buy, 1 sell, 2 deposit), quantity, to Sam.
bool load(val settingsList, val priceList, val eventList)
{
    const auto s = emscripten::convertJSArrayToNumberVector<double>(settingsList);
    const auto p = emscripten::convertJSArrayToNumberVector<double>(priceList);
    const auto e = emscripten::convertJSArrayToNumberVector<double>(eventList);
    if (s.size() != 3 || e.size() % 4 != 0 || e.size() > 4 * sim::Timeline::kMaxEvents) return false;
    if (!whole(s[0], 0, 1e12) || !whole(s[1], 0, 1e12) || !whole(s[2], 0, 1e9)) return false;

    std::vector<sim::Cents> prices;
    for (double value : p)
    {
        if (!whole(value, 0, 1e12)) return false;
        prices.push_back(static_cast<sim::Cents>(value));
    }
    std::vector<sim::Placed> events;
    for (std::size_t i = 0; i < e.size(); i += 4)
    {
        if (!whole(e[i], 0, 1e6) || !whole(e[i + 1], 0, 2) || !whole(e[i + 2], 0, 1e6)) return false;
        const int day = static_cast<int>(e[i]);
        const int quantity = static_cast<int>(e[i + 2]);
        if (e[i + 1] == 0) events.push_back({ day, sim::Buy{ quantity } });
        else if (e[i + 1] == 1) events.push_back({ day, sim::Sell{ quantity } });
        // For money added, quantity counts thousands; older links say 0, meaning one.
        else events.push_back({ day, sim::Deposit{ std::max(quantity, 1) * studio::kDeposit, e[i + 3] != 0 } });
    }
    return studio::restore(*world,
                           { static_cast<sim::Cents>(s[0]), static_cast<sim::Cents>(s[1]),
                             static_cast<std::int64_t>(s[2]) },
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
