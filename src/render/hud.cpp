#include "hud.hpp"

#include <algorithm>
#include <string>

#include "raygui.h"
#include "raylib.h"
#include "text.hpp"

namespace render {
namespace {

constexpr Color kInk = { 62, 52, 90, 255 };
constexpr Color kPanel = { 255, 250, 240, 235 };

// Green for a gain, red for a loss.
Color profitColor(sim::Cents amount)
{
    if (amount > 0) return DARKGREEN;
    if (amount < 0) return MAROON;
    return kInk;
}

std::string formatProfit(sim::Cents amount)
{
    return (amount > 0 ? "+" : "") + sim::formatDollars(amount);
}

// One line of the panel: label on the left, value right-aligned.
void drawRow(float left, float y, const char* label, const std::string& value, Color color)
{
    constexpr float width = 290.0f;
    drawText(label, left, y, 22, kInk);
    drawText(value, left + width - textWidth(value, 22), y, 22, color);
}

void drawPanel(const sim::Portfolio& p, sim::Cents price)
{
    const float left = (float)GetScreenWidth() - 318.0f;
    DrawRectangleRounded({ left - 14, 14, 318, 236 }, 0.12f, 8, kPanel);

    const std::string average =
        p.shares() > 0 ? sim::formatDollars(p.averageCost()) : std::string("-");

    drawRow(left, 24, "Cash", sim::formatDollars(p.cash()), kInk);
    drawRow(left, 54, "Shares", std::to_string(p.shares()), kInk);
    drawRow(left, 84, "Average cost", average, kInk);
    drawRow(left, 124, "Unrealized P/L", formatProfit(p.unrealized(price)),
            profitColor(p.unrealized(price)));
    drawRow(left, 154, "Realized P/L", formatProfit(p.realized()), profitColor(p.realized()));
    drawRow(left, 184, "Total P/L", formatProfit(p.totalProfit(price)),
            profitColor(p.totalProfit(price)));
    drawRow(left, 218, "Money put in", sim::formatDollars(p.deposited()), kInk);
}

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

// raygui handles the click and the label. We paint a rounded shape behind it.
bool button(Rectangle bounds, const char* text, Color fill, bool enabled = true)
{
    const bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), bounds);
    const bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (!enabled) fill = Color{ 190, 190, 200, 255 };
    else if (hover) fill = ColorBrightness(fill, 0.15f);
    if (down) bounds.y += 3;   // pressed in

    DrawRectangleRounded({ bounds.x, bounds.y + 4, bounds.width, bounds.height }, 0.5f, 8,
                         down ? BLANK : ColorBrightness(fill, -0.35f));
    DrawRectangleRounded(bounds, 0.5f, 8, fill);

    if (!enabled) GuiSetState(STATE_DISABLED);
    const bool clicked = GuiButton(bounds, text) != 0;
    GuiSetState(STATE_NORMAL);
    return clicked;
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
    drawText("Right-drag: orbit     Wheel: zoom     Esc: quit",
             18, (float)GetScreenHeight() - 32, 20, kInk);

    drawPanel(portfolio, price);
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
