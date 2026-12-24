#include "widgets.hpp"

#include "raygui.h"
#include "text.hpp"

namespace render {
namespace {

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

}  // namespace

// Right-hand panel with the trader's numbers.
void drawAccountPanel(const sim::Portfolio& p, sim::Cents price)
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

// raygui handles the click and the label. We paint a rounded shape behind it.
bool button(Rectangle bounds, const char* text, Color fill, bool enabled)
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

}  // namespace render
