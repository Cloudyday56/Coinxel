#include <algorithm>
#include <cstdint>
#include <deque>

#include "raylib.h"

#include "portfolio.hpp"
#include "price_model.hpp"
#include "render/camera.hpp"
#include "render/hud.hpp"
#include "render/scene.hpp"
#include "render/text.hpp"

namespace {

constexpr std::uint64_t kSeed = 42;
constexpr float kSecondsPerTick = 0.5f;
constexpr sim::Cents kDepositAmount = 100'000;   // $1,000.00
constexpr std::size_t kHistoryLength = 60;       // 30 seconds of prices

// Everything that survives from one frame to the next.
struct App
{
    sim::PriceModel prices{ kSeed };
    sim::Portfolio portfolio;
    std::deque<sim::Cents> history{ sim::PriceModel::kStartPrice };
    render::OrbitCamera camera;
    render::Scene scene;
    float tickTimer = 0.0f;
    bool paused = false;
};

void updatePrice(App& app)
{
    if (app.paused) return;

    // The screen redraws 60 times a second; the price ticks twice a second.
    // The cap stops a stall (such as dragging the window) causing a burst of ticks.
    app.tickTimer += std::min(GetFrameTime(), 0.25f);
    while (app.tickTimer >= kSecondsPerTick)
    {
        app.prices.step();
        app.history.push_back(app.prices.price());
        if (app.history.size() > kHistoryLength) app.history.pop_front();
        app.tickTimer -= kSecondsPerTick;
    }
}

// Changes the money first, then tells the scene what to animate.
// Trades use the price that was on screen when the button was clicked.
void handle(App& app, const render::HudActions& actions)
{
    const sim::Cents price = app.prices.price();
    sim::Portfolio& portfolio = app.portfolio;

    if (actions.buy && portfolio.buy(price) == sim::TradeResult::Ok)
    {
        app.scene.onBuy(price, portfolio.cash(), portfolio.shares());
    }
    if (actions.sell)
    {
        const sim::Cents realizedBefore = portfolio.realized();
        if (portfolio.sell(price) == sim::TradeResult::Ok)
        {
            app.scene.onSell(price, portfolio.realized() - realizedBefore,
                             portfolio.cash(), portfolio.shares());
        }
    }
    if (actions.addMoney)
    {
        portfolio.deposit(kDepositAmount);
        app.scene.onDeposit(kDepositAmount, portfolio.cash());
    }
    if (actions.togglePause)
    {
        app.paused = !app.paused;
    }
    if (actions.reset)
    {
        app.prices = sim::PriceModel{ kSeed };   // a fresh model replays the same prices
        app.portfolio = sim::Portfolio{};
        app.history = { app.prices.price() };
        app.scene.reset();
        app.tickTimer = 0.0f;
    }
}

// One frame: update, then draw. Kept separate from the loop so that a web
// build can call it once per browser frame later.
void runFrame(App& app)
{
    app.camera.update();
    updatePrice(app);
    app.scene.update(GetFrameTime());

    const sim::Cents price = app.prices.price();
    const sim::Cents lastChange =
        app.history.size() > 1 ? price - app.history[app.history.size() - 2] : 0;

    BeginDrawing();
    ClearBackground(SKYBLUE);

    BeginMode3D(app.camera.camera());
    app.scene.draw3D(app.portfolio.cash(), app.portfolio.shares());
    EndMode3D();

    app.scene.drawLabels(app.camera.camera(), price, lastChange,
                         app.portfolio.cash(), app.portfolio.shares());
    const render::HudActions actions = render::drawHud(app.portfolio, app.history, app.paused);
    EndDrawing();

    handle(app, actions);
}

}  // namespace

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Coinxel");
    SetTargetFPS(60);
    render::loadFont();
    render::initHud();

    {   // App unloads its models at this closing brace, while the window still exists.
        App app;
        while (!WindowShouldClose())   // Esc or the close button
        {
            runFrame(app);
        }
    }

    render::unloadFont();
    CloseWindow();
    return 0;
}
