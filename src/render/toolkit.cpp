#include "toolkit.hpp"

#include "text.hpp"

namespace render {
namespace {

// raylib draws models in flat color by default. This adds one "sun" so that
// faces pointing different ways get different brightness.
#ifdef __EMSCRIPTEN__   // the browser (WebGL) uses an older shader language
const char* kVertexShader = R"(#version 100
attribute vec3 vertexPosition;
attribute vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
varying vec3 normal;
void main()
{
    normal = vec3(matNormal * vec4(vertexNormal, 0.0));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
})";

const char* kFragmentShader = R"(#version 100
precision mediump float;
varying vec3 normal;
uniform vec4 colDiffuse;
void main()
{
    vec3 n = normalize(normal);
    float sun = max(dot(n, normalize(vec3(0.35, 0.85, 0.55))), 0.0);
    float sky = 0.5 + 0.5 * n.y;
    gl_FragColor = vec4(colDiffuse.rgb * (0.42 + 0.16 * sky + 0.50 * sun), 1.0);
})";
#else
const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
out vec3 normal;
void main()
{
    normal = vec3(matNormal * vec4(vertexNormal, 0.0));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
})";

const char* kFragmentShader = R"(#version 330
in vec3 normal;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main()
{
    vec3 n = normalize(normal);
    float sun = max(dot(n, normalize(vec3(0.35, 0.85, 0.55))), 0.0);
    float sky = 0.5 + 0.5 * n.y;
    finalColor = vec4(colDiffuse.rgb * (0.42 + 0.16 * sky + 0.50 * sun), 1.0);
})";
#endif

}  // namespace

int coinsFor(sim::Cents amount)
{
    return static_cast<int>((amount + kCentsPerCoin - 1) / kCentsPerCoin);
}

Shader loadLitShader()
{
    return LoadShaderFromMemory(kVertexShader, kFragmentShader);
}

Model loadModel(const char* name, Shader shader)
{
    const std::string path = std::string(GetApplicationDirectory()) + "assets/models/" + name;
    Model model = LoadModel(path.c_str());
    for (int i = 0; i < model.materialCount; ++i)
    {
        model.materials[i].shader = shader;
    }
    return model;
}

// Text centered on a point of the 3D world, on a rounded background.
void drawTag(const Camera3D& camera, Vector3 at, const std::string& text, float size,
             Color color, float lift)
{
    const Vector2 screen = GetWorldToScreen(at, camera);
    const float width = textWidth(text, size) + 20.0f;
    const Rectangle box = { screen.x - width / 2, screen.y - size / 2 - 4 - lift, width, size + 8 };
    DrawRectangleRounded(box, 0.6f, 8, Fade(RAYWHITE, 0.92f));
    drawText(text, box.x + 10, box.y + 4, size, color);
}

}  // namespace render
