#pragma once

#include "raylib.h"
#include "timeline.hpp"

namespace studio {

// Everything the HUD needs to draw. It only reads.
struct View
{
    const sim::Timeline& timeline;
    const sim::Replay& today;       // events up to the current day
    const sim::Replay& everything;  // events on all days
    int day;
    bool playing;
    bool hideFuture;
};

struct Actions
{
    bool buy = false;
    bool sell = false;
    bool deposit = false;
    bool undo = false;
    bool reset = false;
    bool newCurve = false;
    bool stepBack = false;
    bool stepForward = false;
    bool togglePlay = false;
    bool priceDown = false;
    bool priceUp = false;
    bool toggleHideFuture = false;
};

Actions drawHud(const View& view);

bool onTimeline(Vector2 mouse);   // is the mouse over the price chart?
int dayAt(float mouseX);          // the day under that x position

}  // namespace studio
