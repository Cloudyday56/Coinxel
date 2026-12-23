#include <algorithm>   // std::clamp
#include <cmath>       // std::sin, std::cos

#include "raylib.h"

// Moves the camera around a fixed target: right-drag to orbit, wheel to zoom.
static void UpdateOrbitCamera(Camera3D& camera, float& yaw, float& pitch, float& distance)
{
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
    {
        const Vector2 mouse = GetMouseDelta();
        yaw -= mouse.x * 0.005f;
        pitch += mouse.y * 0.005f;
    }
    pitch = std::clamp(pitch, 0.1f, 1.4f);   // stay above the platform
    distance = std::clamp(distance - GetMouseWheelMove() * 2.0f, 12.0f, 50.0f);

    // Spherical coordinates (angle, angle, radius) to x/y/z.
    camera.position.x = camera.target.x + distance * std::cos(pitch) * std::sin(yaw);
    camera.position.y = camera.target.y + distance * std::sin(pitch);
    camera.position.z = camera.target.z + distance * std::cos(pitch) * std::cos(yaw);
}

static void DrawBlock(Vector3 center, Vector3 size, Color color)
{
    DrawCubeV(center, size, color);
    DrawCubeWiresV(center, size, Fade(BLACK, 0.35f));   // cartoon outline
}

// An 11x11 grass floor (top surface at y = 0) with smaller dirt layers below.
static void DrawPlatform()
{
    for (int x = -5; x <= 5; ++x)
    {
        for (int z = -5; z <= 5; ++z)
        {
            const Color grass = ((x + z) % 2 == 0) ? Color{ 118, 200, 90, 255 }
                                                   : Color{ 100, 182, 76, 255 };
            DrawBlock({ (float)x, -0.5f, (float)z }, { 1.0f, 1.0f, 1.0f }, grass);
        }
    }
    DrawBlock({ 0.0f, -1.5f, 0.0f }, { 11.0f, 1.0f, 11.0f }, Color{ 150, 105, 70, 255 });
    DrawBlock({ 0.0f, -2.5f, 0.0f }, { 8.0f, 1.0f, 8.0f }, Color{ 125, 85, 58, 255 });
}

// Placeholder for the stock price: a fixed stack of 10 blocks.
static void DrawTower()
{
    const float blockHeight = 0.8f;
    for (int i = 0; i < 10; ++i)
    {
        const Color color = (i % 2 == 0) ? GOLD : ORANGE;
        const float y = blockHeight * ((float)i + 0.5f);   // cubes are placed by their center
        DrawBlock({ 0.0f, y, 0.0f }, { 1.6f, blockHeight, 1.6f }, color);
    }
}

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Coinxel");
    SetTargetFPS(60);

    Camera3D camera{};                       // {} zeroes every field
    camera.target = { 0.0f, 3.0f, 0.0f };
    camera.up = { 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    float yaw = 0.8f;
    float pitch = 0.45f;
    float distance = 26.0f;

    while (!WindowShouldClose())             // Esc or the close button
    {
        UpdateOrbitCamera(camera, yaw, pitch, distance);

        BeginDrawing();
        ClearBackground(SKYBLUE);

        BeginMode3D(camera);
        DrawPlatform();
        DrawTower();
        EndMode3D();

        DrawText("Right-drag: orbit    Wheel: zoom    Esc: quit", 16, 16, 20, DARKBLUE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
