#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "render/camera.hpp"
#include "render/exchange_scene.hpp"
#include "timeline.hpp"

// The explorable world. The web page drives it through these functions.
namespace studio {

constexpr sim::Cents kDeposit = 100'000;   // $1,000.00
constexpr int kMaxQuantity = 99;

// Whose eyes the camera looks through.
enum class Perspective { Overview, You, Sam };

struct Studio
{
    Studio();   // create after InitWindow

    std::uint64_t seed = 42;
    sim::Shape shape = sim::Shape::Random;
    float speed = 1.0f;   // playback: 1 is the normal pace
    sim::Timeline timeline{ 42 };
    int day = 0;
    bool playing = false;
    float dayTimer = 0.0f;
    unsigned version = 0;     // goes up on every change, so a UI knows to redraw
    std::optional<sim::Timeline> beforeDrag;   // the curve as it was when a drag began
    Perspective perspective = Perspective::Overview;
    float framedHeight = 0.0f;   // the mountain height the camera has made room for
    render::OrbitCamera camera;
    render::ExchangeScene scene;
};

// Moving one day forward plays that day's events. Any other move just shows the result.
void goTo(Studio& s, int day, bool mayAnimate = true);
void togglePlay(Studio& s);
void setPerspective(Studio& s, Perspective perspective);

// Adds an event on the current day. Returns false, changing nothing, if the
// trader can't afford it or doesn't own enough shares.
bool act(Studio& s, sim::Action action);

void undo(Studio& s);
void removeEvent(Studio& s, int id);
void reset(Studio& s);
void newCurve(Studio& s);                  // another variation of the same shape
void setShape(Studio& s, sim::Shape shape);
void setSettings(Studio& s, sim::Settings settings);
void setSpeed(Studio& s, float speed);
bool restore(Studio& s, sim::Settings settings, const std::vector<sim::Cents>& prices,
             const std::vector<sim::Placed>& events);

// Reshaping by dragging: every move starts again from the curve as it was,
// so dragging back and forth leaves no trace.
void beginDrag(Studio& s);
void dragPrice(Studio& s, int day, sim::Cents price, int radius);
void endDrag(Studio& s);
void paint(Studio& s, int fromDay, sim::Cents fromPrice, int toDay, sim::Cents toPrice);
void setTheme(Studio& s, int theme);

void update(Studio& s);      // camera, playback and animations
void drawWorld(Studio& s);   // the 3D scene and its labels; call inside BeginDrawing

}  // namespace studio
