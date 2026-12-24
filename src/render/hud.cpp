#include "hud.hpp"

#include <algorithm>
#include <string>

#include "raygui.h"
#include "raylib.h"
#include "text.hpp"
#include "widgets.hpp"

namespace render {
namespace {

// A line chart of recent prices, with a gold line at your average cost.
void drawChart(const sim::Portfolio& p, const std::deque<sim::Cents>& history)
{
    const Rectangle box = { (float)GetScreenWidth() - 332, (float)GetScreenHeight() - 176, 318, 162 };
    DrawRectangleRounded(box, 0.12f, 8, kPanel);
    drawText("Recent price", box.x + 14, box.y + 8, 20, kInk);

    auto [low, high] = std::minmax_element(history.begin(), history.end());
    sim::Cents bottom = *low;
    sim::Cents top = *high;
    if (p.shares() > 0)
    {
        bottom = std::min(bottom, p.averageCost());
        top = std::max(top, p.averageCost());
    }
    bottom -= 200;   // $2 of space above and below
    top += 200;

    const Rectangle plot = { box.x + 14, box.y + 38, box.width - 28, box.height - 52 };
    const auto pointY = [&](sim::Cents value) {
        return plot.y + plot.height * (1.0f - (float)(value - bottom) / (float)(top - bottom));
    };

    if (p.shares() > 0)
    {
        const float y = pointY(p.averageCost());
        DrawLineEx({ plot.x, y }, { plot.x + plot.width, y }, 2.0f, ORANGE);
        drawText("your average", plot.x + plot.width - textWidth("your average", 18),
                 box.y + 9, 18, ORANGE);
    }
    for (std::size_t i = 1; i < history.size(); ++i)
    {
        const float step = plot.width / 59.0f;
        DrawLineEx({ plot.x + step * (float)(i - 1), pointY(history[i - 1]) },
                   { plot.x + step * (float)i, pointY(history[i]) },
                   3.0f, history[i] >= history[i - 1] ? DARKGREEN : MAROON);
    }
}

}  // namespace

void initHud()
{
    GuiSetFont(uiFont());
    GuiSetStyle(DEFAULT, TEXT_SIZE, 24);
    GuiSetStyle(BUTTON, BORDER_WIDTH, 0);
    for (int property : { BASE_COLOR_NORMAL, BASE_COLOR_FOCUSED, BASE_COLOR_PRESSED, BASE_COLOR_DISABLED })
    {
        GuiSetStyle(BUTTON, property, ColorToInt(BLANK));
    }
    for (int property : { TEXT_COLOR_NORMAL, TEXT_COLOR_FOCUSED, TEXT_COLOR_PRESSED, TEXT_COLOR_DISABLED })
    {
        GuiSetStyle(BUTTON, property, ColorToInt(WHITE));
    }
}

HudActions drawHud(const sim::Portfolio& portfolio, const std::deque<sim::Cents>& history,
                   bool paused)
{
    const sim::Cents price = history.back();

    drawText("Coinxel", 18, 12, 44, kInk);
    if (paused) drawText("paused", 170, 26, 24, MAROON);
    drawText("1 coin = $25     1 crate = 1 share", 18, (float)GetScreenHeight() - 58, 20, kInk);
#ifdef __EMSCRIPTEN__
    const char* help = "Right-drag: orbit     Wheel: zoom";
#else
    const char* help = "Right-drag: orbit     Wheel: zoom     Esc: quit";
#endif
    drawText(help, 18, (float)GetScreenHeight() - 32, 20, kInk);

    drawAccountPanel(portfolio, price);
    drawChart(portfolio, history);

    HudActions actions;
    actions.buy = button({ 18, 70, 120, 44 }, "Buy 1", { 76, 175, 110, 255 }, portfolio.canBuy(price));
    actions.sell = button({ 150, 70, 120, 44 }, "Sell 1", { 236, 112, 112, 255 }, portfolio.canSell());
    actions.addMoney = button({ 282, 70, 160, 44 }, "Add $1,000", { 232, 165, 50, 255 });
    actions.togglePause = button({ 18, 126, 120, 36 }, paused ? "Resume" : "Pause", { 110, 130, 200, 255 });
    actions.reset = button({ 150, 126, 120, 36 }, "Reset", { 150, 130, 185, 255 });
    return actions;
}

}  // namespace render
