// Desktop entry point.
#include "raylib.h"

#include "app.hpp"
#include "render/hud.hpp"
#include "render/text.hpp"

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Coinxel");
    SetTargetFPS(60);
    render::loadFont();
    render::initHud();

    {   // App unloads its models at this closing brace, while the window still exists.
        app::App app;
        while (!WindowShouldClose())   // Esc or the close button
        {
            app::runFrame(app);
        }
    }

    render::unloadFont();
    CloseWindow();
    return 0;
}
