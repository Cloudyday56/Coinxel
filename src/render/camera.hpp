#pragma once

#include "raylib.h"

namespace render {

// A viewpoint: the direction and distance to look at a target from.
struct Viewpoint
{
    float yaw;
    float pitch;
    float distance;
    Vector3 target;
};

// Orbits a target: right-drag (or left-drag, if turned on) to turn, wheel to zoom.
class OrbitCamera
{
public:
    OrbitCamera();
    bool leftOrbits = false;   // only where nothing else in the window uses the left button
    void update();
    void frame(float targetHeight, float distance);   // sets the view at once
    void flyTo(const Viewpoint& goal);                // glides there
    const Camera3D& camera() const { return camera_; }

private:
    void reposition();

    Camera3D camera_{};
    float yaw_ = 0.8f;
    float pitch_ = 0.6f;
    float distance_ = 23.0f;
    Viewpoint goal_{};
    bool flying_ = false;
};

}  // namespace render
