#include "studio.hpp"

#include <algorithm>
#include <variant>

#include "raylib.h"

namespace studio {
namespace {

constexpr float kSecondsPerDay = 0.6f;

void animate(Studio& s, const sim::Outcome& o)
{
    if (!o.applied) return;
    if (const auto* buy = std::get_if<sim::Buy>(&o.event.action))
    {
        s.scene.onBuy(o.price * buy->quantity, o.cashAfter, o.sharesAfter, buy->quantity);
    }
    else if (const auto* sell = std::get_if<sim::Sell>(&o.event.action))
    {
        s.scene.onSell(o.price * sell->quantity, o.gain, o.cashAfter, o.sharesAfter, sell->quantity);
    }
    else
    {
        s.scene.onDeposit(std::get<sim::Deposit>(o.event.action).amount, o.cashAfter);
    }
}

// Call after anything that changes what the world shows.
void changed(Studio& s)
{
    ++s.version;
}

}  // namespace

Studio::Studio()
{
    camera.frame(-3.6f, 29.0f);   // leaves room for the timeline below the island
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
        return;
    }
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
    animate(s, outcome);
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
    s.timeline = sim::Timeline{ s.seed };
    s.beforeDrag.reset();
    s.day = 0;
    s.playing = false;
    s.scene.reset();
    changed(s);
}

void newCurve(Studio& s)
{
    s.timeline.regenerate(++s.seed);   // your trades stay, and are recalculated
    changed(s);
}

void nudgePrice(Studio& s, sim::Cents delta)
{
    s.timeline.nudge(s.day, delta);
    changed(s);
}

void beginDrag(Studio& s)
{
    s.beforeDrag = s.timeline;
}

void dragPrice(Studio& s, int day, sim::Cents price, int radius)
{
    if (!s.beforeDrag || day < 0 || day >= sim::Timeline::kDays) return;
    s.timeline = *s.beforeDrag;
    s.timeline.nudge(day, price - s.timeline.price(day), std::clamp(radius, 0, 15));
    changed(s);
}

void endDrag(Studio& s)
{
    s.beforeDrag.reset();
}

void update(Studio& s)
{
    s.camera.update();
    if (s.playing)
    {
        s.dayTimer += std::min(GetFrameTime(), 0.25f);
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
    const sim::Portfolio portfolio = s.timeline.replay(s.day).portfolio;
    const sim::Cents price = s.timeline.price(s.day);
    const sim::Cents change = s.day > 0 ? price - s.timeline.price(s.day - 1) : 0;

    BeginMode3D(s.camera.camera());
    s.scene.draw3D(portfolio.cash(), portfolio.shares());
    EndMode3D();

    s.scene.drawLabels(s.camera.camera(), price, change, portfolio.cash(), portfolio.shares());
}

}  // namespace studio
