// Web entry point. C++ owns the world and draws it; the HTML page calls the
// functions bound at the bottom of this file.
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
EM_JS(int, browserWidth, (), { return window.innerWidth; });
EM_JS(int, browserHeight, (), { return window.innerHeight; });

namespace {

studio::Studio* world = nullptr;   // created once in main, lives as long as the page

void frame()
{
    // Keep the canvas the same size as the browser window.
    if (browserWidth() != GetScreenWidth() || browserHeight() != GetScreenHeight())
    {
        SetWindowSize(browserWidth(), browserHeight());
    }
    studio::update(*world);
    BeginDrawing();
    ClearBackground(SKYBLUE);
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

// A snapshot of everything the page shows.
val state()
{
    const sim::Timeline& timeline = world->timeline;
    const sim::Portfolio now = timeline.replay(world->day).portfolio;
    const sim::Cents price = timeline.price(world->day);

    val prices = val::array();
    for (int day = 0; day < sim::Timeline::kDays; ++day)
    {
        prices.call<void>("push", number(timeline.price(day)));
    }

    val events = val::array();
    for (const sim::Outcome& o : timeline.replay(sim::Timeline::kDays - 1).outcomes)
    {
        val event = val::object();
        event.set("id", o.event.id);
        event.set("day", o.event.day);
        event.set("applied", o.applied);
        event.set("price", number(o.price));
        event.set("gain", number(o.gain));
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
            event.set("quantity", 0);
        }
        events.call<void>("push", event);
    }

    val result = val::object();
    result.set("day", world->day);
    result.set("playing", world->playing);
    result.set("price", number(price));
    result.set("cash", number(now.cash()));
    result.set("shares", number(now.shares()));
    result.set("averageCost", number(now.averageCost()));
    result.set("unrealized", number(now.unrealized(price)));
    result.set("realized", number(now.realized()));
    result.set("totalProfit", number(now.totalProfit(price)));
    result.set("deposited", number(now.deposited()));
    result.set("prices", prices);
    result.set("events", events);
    return result;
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

void deposit() { studio::act(*world, sim::Deposit{ studio::kDeposit }); }
void setDay(int day) { world->playing = false; studio::goTo(*world, day, false); }
void step(int days) { world->playing = false; studio::goTo(*world, world->day + days); }
void togglePlay() { studio::togglePlay(*world); }
void undo() { studio::undo(*world); }
void removeEvent(int id) { studio::removeEvent(*world, id); }
void reset() { studio::reset(*world); }
void newCurve() { studio::newCurve(*world); }
void beginDrag() { studio::beginDrag(*world); }
void endDrag() { studio::endDrag(*world); }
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
    emscripten::function("setDay", &setDay);
    emscripten::function("step", &step);
    emscripten::function("togglePlay", &togglePlay);
    emscripten::function("undo", &undo);
    emscripten::function("removeEvent", &removeEvent);
    emscripten::function("reset", &reset);
    emscripten::function("newCurve", &newCurve);
    emscripten::function("beginDrag", &beginDrag);
    emscripten::function("dragPrice", &dragPrice);
    emscripten::function("endDrag", &endDrag);
}

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(browserWidth(), browserHeight(), "Coinxel");
    render::loadFont();

    static studio::Studio instance;
    world = &instance;
    emscripten_set_main_loop(frame, 0, false);   // 0 = the browser's refresh rate
}
