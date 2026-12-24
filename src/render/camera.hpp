#pragma once

#include "raylib.h"

namespace render {

// Orbits a fixed target: right-drag to turn, wheel to zoom.
class OrbitCamera
{
public:
    OrbitCamera();
    void update();
    void frame(float targetHeight, float distance);   // sets the view
    const Camera3D& camera() const { return camera_; }

private:
    void reposition();

    Camera3D camera_{};
    float yaw_ = 0.8f;
    float pitch_ = 0.6f;
    float distance_ = 23.0f;
};

}  // namespace render
