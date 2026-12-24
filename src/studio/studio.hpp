#pragma once

#include <cstdint>
#include <optional>

#include "render/camera.hpp"
#include "render/scene.hpp"
#include "timeline.hpp"

// The explorable world. The desktop window and the web page both drive it
// through these functions, so the rules live in one place.
namespace studio {

constexpr sim::Cents kDeposit = 100'000;   // $1,000.00
constexpr int kMaxQuantity = 99;

struct Studio
{
    Studio();   // create after InitWindow

    std::uint64_t seed = 42;
    sim::Timeline timeline{ 42 };
    int day = 0;
    bool playing = false;
    bool scrubbing = false;   // desktop only: the mouse is dragging the chart
    float dayTimer = 0.0f;
    unsigned version = 0;     // goes up on every change, so a UI knows to redraw
    std::optional<sim::Timeline> beforeDrag;   // the curve as it was when a drag began
    render::OrbitCamera camera;
    render::Scene scene;
};

// Moving one day forward plays that day's events. Any other move just shows the result.
void goTo(Studio& s, int day, bool mayAnimate = true);
void togglePlay(Studio& s);

// Adds an event on the current day. Returns false, changing nothing, if the
// trader can't afford it or doesn't own enough shares.
bool act(Studio& s, sim::Action action);

void undo(Studio& s);
void removeEvent(Studio& s, int id);
void reset(Studio& s);
void newCurve(Studio& s);
void nudgePrice(Studio& s, sim::Cents delta);

// Reshaping by dragging: every move starts again from the curve as it was,
// so dragging back and forth leaves no trace.
void beginDrag(Studio& s);
void dragPrice(Studio& s, int day, sim::Cents price, int radius);
void endDrag(Studio& s);

void update(Studio& s);      // camera, playback and animations
void drawWorld(Studio& s);   // the 3D scene and its labels; call inside BeginDrawing

}  // namespace studio
