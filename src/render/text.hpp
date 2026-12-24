#pragma once

#include <string>

#include "raylib.h"

namespace render {

void loadFont();     // call once, after InitWindow
void unloadFont();   // call once, before CloseWindow
const Font& uiFont();

void drawText(const std::string& text, float x, float y, float size, Color color);
float textWidth(const std::string& text, float size);

}  // namespace render
