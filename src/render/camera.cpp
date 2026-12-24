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

void OrbitCamera::update()
{
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        const Vector2 mouse = GetMouseDelta();
        yaw_ -= mouse.x * 0.005f;
        pitch_ += mouse.y * 0.005f;
    }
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
