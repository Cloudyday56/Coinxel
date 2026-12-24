#pragma once

#include <string>

#include "money.hpp"
#include "raylib.h"

// Drawing helpers shared by the two scenes.
namespace render {

constexpr sim::Cents kCentsPerCoin = 2'500;   // one coin is $25

// Coins needed to show an amount, rounding up so any cash shows at least one.
int coinsFor(sim::Cents amount);

Shader loadLitShader();   // flat colors plus one "sun"
Model loadModel(const char* name, Shader shader);

// Text centered on a point of the 3D world, on a rounded background.
void drawTag(const Camera3D& camera, Vector3 at, const std::string& text, float size,
             Color color, float lift = 0.0f);

}  // namespace render
