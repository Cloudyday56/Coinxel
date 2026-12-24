#pragma once

#include <deque>

#include "money.hpp"
#include "portfolio.hpp"

namespace render {

// Which buttons were clicked this frame.
struct HudActions
{
    bool togglePause = false;
    bool reset = false;
    bool buy = false;
    bool sell = false;
    bool addMoney = false;
};

void initHud();   // call once, after loadFont

// Reads the portfolio and reports clicks. It never changes anything itself.
// 'history' holds recent prices, oldest first, and ends with the current price.
HudActions drawHud(const sim::Portfolio& portfolio, const std::deque<sim::Cents>& history,
                   bool paused);

}  // namespace render
