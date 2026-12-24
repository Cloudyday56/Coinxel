#pragma once

#include <cstdint>
#include <deque>

#include "portfolio.hpp"
#include "price_model.hpp"
#include "render/camera.hpp"
#include "render/hud.hpp"
#include "render/scene.hpp"

// The game itself, shared by the desktop and web entry points.
namespace app {

constexpr std::uint64_t kSeed = 42;

// Everything that survives from one frame to the next.
struct App
{
    sim::PriceModel prices{ kSeed };
    sim::Portfolio portfolio;
    std::deque<sim::Cents> history{ sim::PriceModel::kStartPrice };
    render::OrbitCamera camera;
    render::Scene scene;   // loads models, so create App after InitWindow
    float tickTimer = 0.0f;
    bool paused = false;
};

// One frame: update, then draw.
void runFrame(App& app);

}  // namespace app
