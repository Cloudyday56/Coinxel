#pragma once

#include <string>

#include "money.hpp"
#include "portfolio.hpp"
#include "raylib.h"

namespace render {

inline constexpr Color kInk = { 62, 52, 90, 255 };
inline constexpr Color kPanel = { 255, 250, 240, 235 };

// A rounded raygui button. Returns true when clicked.
bool button(Rectangle bounds, const char* text, Color fill, bool enabled = true);

// Cash, shares and profit/loss, in the top right corner.
void drawAccountPanel(const sim::Portfolio& portfolio, sim::Cents price);

}  // namespace render
