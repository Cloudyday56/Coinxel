#include "studio_desktop.hpp"

#include "raylib.h"
#include "studio_hud.hpp"

namespace studio {
namespace {

constexpr sim::Cents kPriceNudge = 200;   // $2.00 per key press

bool pressedOrHeld(int key)
{
    return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

// Keys do the same things as the buttons. Read them before drawing, because
// EndDrawing moves input on to the next frame.
Actions readKeys()
{
    Actions keys;
    keys.togglePlay = IsKeyPressed(KEY_SPACE);
    keys.stepBack = pressedOrHeld(KEY_LEFT);
    keys.stepForward = pressedOrHeld(KEY_RIGHT);
    keys.priceDown = pressedOrHeld(KEY_DOWN);
    keys.priceUp = pressedOrHeld(KEY_UP);
    return keys;
}

void handle(Studio& s, const Actions& a, bool& hideFuture)
{
    if (a.buy) act(s, sim::Buy{});
    if (a.sell) act(s, sim::Sell{});
    if (a.deposit) act(s, sim::Deposit{ kDeposit });
    if (a.undo) undo(s);
    if (a.reset) reset(s);
    if (a.newCurve) newCurve(s);
    if (a.priceDown) nudgePrice(s, -kPriceNudge);
    if (a.priceUp) nudgePrice(s, kPriceNudge);
    if (a.toggleHideFuture) hideFuture = !hideFuture;
    if (a.stepBack) { s.playing = false; goTo(s, s.day - 1); }
    if (a.stepForward) { s.playing = false; goTo(s, s.day + 1); }
    if (a.togglePlay) togglePlay(s);
}

}  // namespace

void runDesktopFrame(Studio& s)
{
    static bool hideFuture = false;
    const Actions keys = readKeys();

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && onTimeline(GetMousePosition()))
    {
        s.scrubbing = true;
        s.playing = false;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) s.scrubbing = false;
    if (s.scrubbing) goTo(s, dayAt(GetMousePosition().x), false);
    update(s);

    const sim::Replay today = s.timeline.replay(s.day);
    const sim::Replay everything = s.timeline.replay(sim::Timeline::kDays - 1);

    BeginDrawing();
    ClearBackground(SKYBLUE);
    drawWorld(s);
    Actions actions = drawHud({ s.timeline, today, everything, s.day, s.playing, hideFuture });
    EndDrawing();

    actions.togglePlay |= keys.togglePlay;
    actions.stepBack |= keys.stepBack;
    actions.stepForward |= keys.stepForward;
    actions.priceDown |= keys.priceDown;
    actions.priceUp |= keys.priceUp;
    handle(s, actions, hideFuture);
}

}  // namespace studio
