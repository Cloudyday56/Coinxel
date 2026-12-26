#include "camera.hpp"

#include <algorithm>
#include <cmath>

namespace render {

OrbitCamera::OrbitCamera()
{
    camera_.target = { 0.0f, 0.5f, 0.0f };
    camera_.up = { 0.0f, 1.0f, 0.0f };
    camera_.fovy = 45.0f;
    camera_.projection = CAMERA_PERSPECTIVE;
    reposition();
}

void OrbitCamera::frame(float targetHeight, float distance)
{
    camera_.target.y = targetHeight;
    distance_ = distance;
    reposition();
}

void OrbitCamera::flyTo(const Viewpoint& goal)
{
    goal_ = goal;
    flying_ = true;
}

void OrbitCamera::update()
{
    const bool dragging = IsMouseButtonDown(MOUSE_BUTTON_RIGHT)
                          || (leftOrbits && IsMouseButtonDown(MOUSE_BUTTON_LEFT));
    const Vector2 moved = dragging ? GetMouseDelta() : Vector2{};
    // Dragging or zooming takes over from a flight. A click without movement does not.
    if (moved.x != 0.0f || moved.y != 0.0f || GetMouseWheelMove() != 0.0f) flying_ = false;
    if (flying_)
    {
        // Cover a share of what is left each frame: fast at first, then gentle.
        const float share = 1.0f - std::exp(-5.0f * GetFrameTime());
        yaw_ += std::remainder(goal_.yaw - yaw_, 2.0f * PI) * share;   // the short way round
        pitch_ += (goal_.pitch - pitch_) * share;
        distance_ += (goal_.distance - distance_) * share;
        camera_.target.x += (goal_.target.x - camera_.target.x) * share;
        camera_.target.y += (goal_.target.y - camera_.target.y) * share;
        camera_.target.z += (goal_.target.z - camera_.target.z) * share;
    }
    yaw_ -= moved.x * 0.005f;
    pitch_ += moved.y * 0.005f;
    pitch_ = std::clamp(pitch_, 0.1f, 1.4f);   // stay above the platform
    distance_ = std::clamp(distance_ - GetMouseWheelMove() * 2.0f, 12.0f, 50.0f);
    reposition();
}

// Spherical coordinates (angle, angle, radius) to x/y/z.
void OrbitCamera::reposition()
{
    camera_.position.x = camera_.target.x + distance_ * std::cos(pitch_) * std::sin(yaw_);
    camera_.position.y = camera_.target.y + distance_ * std::sin(pitch_);
    camera_.position.z = camera_.target.z + distance_ * std::cos(pitch_) * std::cos(yaw_);
}

}  // namespace render
