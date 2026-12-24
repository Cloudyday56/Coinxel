#include "text.hpp"

namespace render {
namespace {

Font font{};

}  // namespace

void loadFont()
{
    const std::string path = std::string(GetApplicationDirectory()) + "assets/fonts/Sniglet-Regular.ttf";
    font = LoadFontEx(path.c_str(), 64, nullptr, 0);
    GenTextureMipmaps(&font.texture);   // keeps small sizes smooth
    SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
}

void unloadFont()
{
    UnloadFont(font);
}

const Font& uiFont()
{
    return font;
}

void drawText(const std::string& text, float x, float y, float size, Color color)
{
    DrawTextEx(font, text.c_str(), { x, y }, size, 0.5f, color);
}

float textWidth(const std::string& text, float size)
{
    return MeasureTextEx(font, text.c_str(), size, 0.5f).x;
}

}  // namespace render
