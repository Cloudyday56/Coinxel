// Desktop entry point for the studio, so it can be run and debugged in CLion.
#include "raylib.h"

#include "render/hud.hpp"
#include "render/text.hpp"
#include "studio_desktop.hpp"

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1280, 720, "Coinxel Studio");
    SetTargetFPS(60);
    render::loadFont();
    render::initHud();

    {   // the studio unloads its models here, while the window still exists
        studio::Studio world;
        while (!WindowShouldClose())
        {
            studio::runDesktopFrame(world);
        }
    }

    render::unloadFont();
    CloseWindow();
    return 0;
}
