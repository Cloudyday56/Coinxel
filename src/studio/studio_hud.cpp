#include "studio_hud.hpp"

#include <algorithm>
#include <string>
#include <variant>

#include "calendar.hpp"
#include "render/text.hpp"
#include "render/widgets.hpp"

namespace studio {
namespace {

constexpr int kLast = sim::Timeline::kDays - 1;

Rectangle chartBox()
{
    return { 14, (float)GetScreenHeight() - 184, (float)GetScreenWidth() - 28, 170 };
}

Rectangle plotArea()
{
    const Rectangle box = chartBox();
    return { box.x + 18, box.y + 46, box.width - 36, box.height - 64 };
}

float dayX(int day)
{
    const Rectangle plot = plotArea();
    return plot.x + plot.width * (float)day / (float)kLast;
}

void drawTimeline(const View& view)
{
    using render::kInk;
    const Rectangle box = chartBox();
    const Rectangle plot = plotArea();
    DrawRectangleRounded(box, 0.1f, 8, render::kPanel);

    render::drawText(sim::tradingDate(view.day), box.x + 18, box.y + 10, 26, kInk);
    render::drawText("day " + std::to_string(view.day + 1) + " of " + std::to_string(kLast + 1),
                     box.x + 190, box.y + 14, 20, GRAY);
    const char* hint = "click or drag the chart to travel in time";
    render::drawText(hint, box.x + box.width - 18 - render::textWidth(hint, 18), box.y + 15, 18, GRAY);

    // Vertical scale, from the prices that are on screen.
    const int shown = view.hideFuture ? view.day : kLast;
    sim::Cents low = view.timeline.price(0);
    sim::Cents high = low;
    for (int d = 0; d <= shown; ++d)
    {
        low = std::min(low, view.timeline.price(d));
        high = std::max(high, view.timeline.price(d));
    }
    low -= 500;
    high += 500;
    const auto priceY = [&](sim::Cents value) {
        return plot.y + plot.height * (1.0f - (float)(value - low) / (float)(high - low));
    };

    const sim::Portfolio& now = view.today.portfolio;
    if (now.shares() > 0 && now.averageCost() > low && now.averageCost() < high)
    {
        const float y = priceY(now.averageCost());
        DrawLineEx({ plot.x, y }, { plot.x + plot.width, y }, 2.0f, ORANGE);
    }

    for (int d = 1; d <= shown; ++d)
    {
        const bool up = view.timeline.price(d) >= view.timeline.price(d - 1);
        Color color = up ? DARKGREEN : MAROON;
        if (d > view.day) color = Fade(color, 0.3f);   // the future is faded
        DrawLineEx({ dayX(d - 1), priceY(view.timeline.price(d - 1)) },
                   { dayX(d), priceY(view.timeline.price(d)) }, 3.0f, color);
    }

    // Markers: green triangle = buy, red = sell, gray dot = couldn't happen.
    for (const sim::Outcome& o : view.everything.outcomes)
    {
        const int d = o.event.day;
        if (d > shown) continue;
        const float x = dayX(d);
        const float y = priceY(view.timeline.price(d));
        if (std::holds_alternative<sim::Deposit>(o.event.action))
        {
            DrawCircleV({ x, plot.y + plot.height + 6 }, 6, GOLD);
        }
        else if (!o.applied)
        {
            DrawCircleV({ x, y }, 6, GRAY);
        }
        else if (std::holds_alternative<sim::Buy>(o.event.action))
        {
            DrawTriangle({ x, y + 6 }, { x - 9, y + 21 }, { x + 9, y + 21 }, DARKGREEN);
        }
        else
        {
            DrawTriangle({ x - 9, y - 21 }, { x, y - 6 }, { x + 9, y - 21 }, RED);
        }
    }

    const float x = dayX(view.day);
    DrawLineEx({ x, plot.y - 4 }, { x, plot.y + plot.height + 8 }, 2.0f, Fade(kInk, 0.6f));
    DrawCircleV({ x, priceY(view.timeline.price(view.day)) }, 7, kInk);
}

}  // namespace

bool onTimeline(Vector2 mouse)
{
    Rectangle plot = plotArea();
    plot.x -= 10;
    plot.width += 20;
    plot.y -= 8;
    plot.height += 20;
    return CheckCollisionPointRec(mouse, plot);
}

int dayAt(float mouseX)
{
    const Rectangle plot = plotArea();
    const float share = (mouseX - plot.x) / plot.width;
    return std::clamp((int)(share * (float)kLast + 0.5f), 0, kLast);
}

Actions drawHud(const View& view)
{
    using render::button;
    using render::kInk;
    const sim::Portfolio& now = view.today.portfolio;
    const sim::Cents price = view.timeline.price(view.day);

    render::drawText("Coinxel", 18, 12, 44, kInk);
    render::drawText("1 coin = $25     1 crate = 1 share", 18, 172, 20, kInk);
    render::drawText("Space: play    Left/Right: day    Up/Down: price", 18, 198, 18, kInk);
    render::drawText("Right-drag: orbit    Wheel: zoom", 18, 220, 18, kInk);

    render::drawAccountPanel(now, price);

    const auto skipped = std::count_if(view.everything.outcomes.begin(), view.everything.outcomes.end(),
                                       [](const sim::Outcome& o) { return !o.applied; });
    if (skipped > 0)
    {
        render::drawText(std::to_string(skipped) + " trade(s) can't happen (gray dots)",
                         (float)GetScreenWidth() - 318, 258, 18, MAROON);
    }

    Actions actions;
    actions.buy = button({ 18, 70, 120, 44 }, "Buy 1", { 76, 175, 110, 255 }, now.canBuy(price));
    actions.sell = button({ 150, 70, 120, 44 }, "Sell 1", { 236, 112, 112, 255 }, now.canSell());
    actions.deposit = button({ 282, 70, 160, 44 }, "Add $1,000", { 232, 165, 50, 255 });
    actions.undo = button({ 18, 126, 100, 36 }, "Undo", { 150, 130, 185, 255 }, view.timeline.hasEvents());
    actions.reset = button({ 130, 126, 100, 36 }, "Reset", { 150, 130, 185, 255 });
    actions.newCurve = button({ 242, 126, 150, 36 }, "New curve", { 80, 160, 170, 255 });

    const float y = (float)GetScreenHeight() - 232;
    const Color blue = { 110, 130, 200, 255 };
    actions.stepBack = button({ 18, y, 90, 36 }, "< Day", blue, view.day > 0);
    actions.togglePlay = button({ 118, y, 110, 36 }, view.playing ? "Pause" : "Play", blue);
    actions.stepForward = button({ 238, y, 90, 36 }, "Day >", blue, view.day < kLast);
    actions.priceDown = button({ 352, y, 110, 36 }, "Price -", { 200, 110, 140, 255 });
    actions.priceUp = button({ 472, y, 110, 36 }, "Price +", { 90, 160, 110, 255 });
    actions.toggleHideFuture = button({ 606, y, 180, 36 },
                                      view.hideFuture ? "Show future" : "Hide future",
                                      { 130, 120, 150, 255 });

    drawTimeline(view);
    return actions;
}

}  // namespace studio
