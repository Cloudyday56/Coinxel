#include "scene.hpp"

#include <algorithm>
#include <cmath>

#include "text.hpp"

namespace render {
namespace {

constexpr sim::Cents kCentsPerCoin = 2'500;   // one coin is $25
constexpr int kMaxCoins = 200;                // most coins drawn in your pile
constexpr int kMaxCrates = 27;
constexpr int kMaxFlyingCoins = 12;           // per trade
constexpr int kMaxFlyingCrates = 8;

constexpr Vector3 kMarket = { 2.6f, 0.0f, -2.6f };
constexpr Vector3 kCounter = { 2.6f, 1.2f, -1.9f };   // front of the stall
constexpr Vector3 kYourLabel = { -4.6f, 0.2f, 4.6f };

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

// Coins needed to show an amount, rounding up so any cash shows at least one.
int coinsFor(sim::Cents amount)
{
    return static_cast<int>((amount + kCentsPerCoin - 1) / kCentsPerCoin);
}

// Your coins stand in stacks of 10, five stacks to a row.
Vector3 coinSlot(int index)
{
    index = std::clamp(index, 0, kMaxCoins - 1);
    const int stack = index / 10;
    return { -4.5f + 0.85f * (float)(stack % 5),
             0.08f + 0.145f * (float)(index % 10),
             -0.3f + 0.85f * (float)(stack / 5) };
}

// Your crates fill a 3x3 square, then stack upward.
Vector3 crateSlot(int index)
{
    index = std::clamp(index, 0, kMaxCrates - 1);
    return { -2.0f + 0.8f * (float)(index % 3),
             0.34f + 0.7f * (float)(index / 9),
             2.6f + 0.8f * (float)((index / 3) % 3) };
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
             Color color, float lift = 0.0f)
{
    const Vector2 screen = GetWorldToScreen(at, camera);
    const float width = textWidth(text, size) + 20.0f;
    const Rectangle box = { screen.x - width / 2, screen.y - size / 2 - 4 - lift, width, size + 8 };
    DrawRectangleRounded(box, 0.6f, 8, Fade(RAYWHITE, 0.92f));
    drawText(text, box.x + 10, box.y + 4, size, color);
}

}  // namespace

Scene::Scene()
{
    shader_ = LoadShaderFromMemory(kVertexShader, kFragmentShader);
    island_ = loadModel("island.glb", shader_);
    market_ = loadModel("market.glb", shader_);
    coin_ = loadModel("coin.glb", shader_);
    crate_ = loadModel("crate.glb", shader_);
}

Scene::~Scene()
{
    for (Model* model : { &island_, &market_, &coin_, &crate_ })
    {
        UnloadModel(*model);
    }
    UnloadShader(shader_);
}

void Scene::onBuy(sim::Cents total, sim::Cents cashAfter, std::int64_t sharesAfter, int quantity)
{
    // Coins go from your pile to the market, then a crate comes to you.
    const int count = std::clamp(coinsFor(total), 1, kMaxFlyingCoins);
    for (int i = 0; i < count; ++i)
    {
        flights_.push_back({ Item::Coin, coinSlot(coinsFor(cashAfter) + i), kCounter,
                             0.05f * (float)i, 0.7f });
    }
    const int crates = std::min(quantity, kMaxFlyingCrates);
    for (int i = 0; i < crates; ++i)
    {
        flights_.push_back({ Item::Crate, kCounter, crateSlot((int)sharesAfter - crates + i),
                             0.45f + 0.08f * (float)i, 0.8f, 0.0f, true });
    }
    popups_.push_back({ "Paid " + sim::formatDollars(total), DARKBLUE });
}

void Scene::onSell(sim::Cents total, sim::Cents gain, sim::Cents cashAfter, std::int64_t sharesAfter,
                   int quantity)
{
    // A crate goes to the market, then coins come back to you.
    for (int i = 0; i < std::min(quantity, kMaxFlyingCrates); ++i)
    {
        flights_.push_back({ Item::Crate, crateSlot((int)sharesAfter + i), kCounter,
                             0.08f * (float)i, 0.7f });
    }

    const int count = std::clamp(coinsFor(total), 1, kMaxFlyingCoins);
    for (int i = 0; i < count; ++i)
    {
        flights_.push_back({ Item::Coin, kCounter, coinSlot(coinsFor(cashAfter) - count + i),
                             0.4f + 0.07f * (float)i, 0.8f, 0.0f, true, gain > 0 });
    }

    if (gain > 0)
    {
        popups_.push_back({ "+" + sim::formatDollars(gain) + " gain!", DARKGREEN });
    }
    else if (gain < 0)
    {
        popups_.push_back({ sim::formatDollars(gain) + " loss", MAROON });
    }
    else
    {
        popups_.push_back({ "Broke even", DARKGRAY });
    }
}

void Scene::onDeposit(sim::Cents amount, sim::Cents cashAfter)
{
    // New coins drop from the sky onto your pile.
    const int count = coinsFor(amount);
    for (int i = 0; i < count; ++i)
    {
        const Vector3 to = coinSlot(coinsFor(cashAfter) - count + i);
        flights_.push_back({ Item::Coin, { to.x, to.y + 6.0f, to.z }, to,
                             0.02f * (float)i, 0.5f, 0.0f, true });
    }
    popups_.push_back({ "+" + sim::formatDollars(amount) + " added", DARKBLUE });
}

void Scene::reset()
{
    flights_.clear();
    popups_.clear();
}

void Scene::update(float seconds)
{
    for (Flight& flight : flights_) flight.age += seconds;
    for (Popup& popup : popups_) popup.age += seconds;

    // Lambdas decide what to remove.
    std::erase_if(flights_, [](const Flight& f) { return f.age >= f.delay + f.duration; });
    std::erase_if(popups_, [](const Popup& p) { return p.age >= 1.8f; });
}

int Scene::incoming(Item item) const
{
    return static_cast<int>(std::count_if(flights_.begin(), flights_.end(),
        [item](const Flight& f) { return f.toYou && f.item == item; }));
}

void Scene::drawItem(Item item, Vector3 position, float spin) const
{
    const Model& model = (item == Item::Coin) ? coin_ : crate_;
    DrawModelEx(model, position, { 1.0f, 0.0f, 0.0f }, spin, { 1.0f, 1.0f, 1.0f }, WHITE);
}

void Scene::draw3D(sim::Cents cash, std::int64_t shares) const
{
    DrawModel(island_, { 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
    DrawModel(market_, kMarket, 1.0f, WHITE);

    // Your piles, leaving out anything still on its way to you.
    const int coins = std::min(coinsFor(cash) - incoming(Item::Coin), kMaxCoins);
    for (int i = 0; i < coins; ++i)
    {
        drawItem(Item::Coin, coinSlot(i), 0.0f);
    }
    const int crates = std::min((int)shares - incoming(Item::Crate), kMaxCrates);
    for (int i = 0; i < crates; ++i)
    {
        drawItem(Item::Crate, crateSlot(i), 0.0f);
    }

    for (const Flight& f : flights_)
    {
        const float t = std::clamp((f.age - f.delay) / f.duration, 0.0f, 1.0f);
        // Waiting items sit at their start. Falling money doesn't need to be seen waiting.
        if (t <= 0.0f && f.from.y > 4.0f) continue;

        const float eased = t * t * (3.0f - 2.0f * t);   // slow start and stop
        const bool falling = f.from.x == f.to.x && f.from.z == f.to.z;
        const float arc = falling ? 0.0f : std::sin(t * PI) * 2.5f;
        const Vector3 position = { f.from.x + (f.to.x - f.from.x) * eased,
                                   f.from.y + (f.to.y - f.from.y) * eased + arc,
                                   f.from.z + (f.to.z - f.from.z) * eased };
        drawItem(f.item, position, falling ? 0.0f : t * 360.0f);

        if (f.sparkle && t > 0.0f)
        {
            for (int i = 0; i < 3; ++i)
            {
                const float angle = f.age * 9.0f + (float)i * 2.1f;
                const Vector3 at = { position.x + 0.5f * std::cos(angle),
                                     position.y + 0.3f * std::sin(angle * 1.7f),
                                     position.z + 0.5f * std::sin(angle) };
                DrawCube(at, 0.09f, 0.09f, 0.09f, Color{ 190, 255, 120, 255 });
            }
        }
    }
}

void Scene::drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                       sim::Cents cash, std::int64_t shares) const
{
    // The price tag floating over the market, with an arrow for the last move.
    const Color color = lastChange > 0 ? DARKGREEN : lastChange < 0 ? MAROON : DARKGRAY;
    const std::string priceText = "1 share: " + sim::formatDollars(price);
    const Vector2 top = GetWorldToScreen({ kMarket.x, 4.7f, kMarket.z }, camera);
    const float width = textWidth(priceText, 30) + 58.0f;
    const float left = top.x - width / 2;
    DrawRectangleRounded({ left, top.y - 24, width, 46 }, 0.6f, 8, Fade(RAYWHITE, 0.95f));
    drawText(priceText, left + 14, top.y - 16, 30, color);

    const float ax = left + width - 24;
    if (lastChange > 0)
    {
        DrawTriangle({ ax, top.y - 10 }, { ax - 10, top.y + 8 }, { ax + 10, top.y + 8 }, color);
    }
    else if (lastChange < 0)
    {
        DrawTriangle({ ax - 10, top.y - 9 }, { ax, top.y + 9 }, { ax + 10, top.y - 9 }, color);
    }

    drawTag(camera, kYourLabel, "YOU", 22, DARKBLUE);
    drawTag(camera, { 4.8f, 0.2f, -0.2f }, "MARKET", 22, DARKPURPLE);

    const int hiddenCoins = coinsFor(cash) - kMaxCoins;
    if (hiddenCoins > 0)
    {
        drawTag(camera, { -2.8f, 2.0f, 0.9f }, "+" + std::to_string(hiddenCoins) + " coins", 20, DARKGRAY);
    }
    if (shares > kMaxCrates)
    {
        drawTag(camera, { -1.2f, 2.8f, 3.4f }, "+" + std::to_string(shares - kMaxCrates) + " shares", 20, DARKGRAY);
    }

    // Trade messages rise and fade above your side.
    for (std::size_t i = 0; i < popups_.size(); ++i)
    {
        const Popup& p = popups_[i];
        // Messages created at the same moment stack instead of overlapping.
        int below = 0;
        for (std::size_t j = 0; j < i; ++j)
        {
            if (popups_[j].age - p.age < 0.05f) ++below;
        }
        drawTag(camera, { -2.5f, 2.6f, 1.5f }, p.text, 26, Fade(p.color, std::min(1.0f, 1.8f - p.age)),
                p.age * 40.0f + 36.0f * (float)below);
    }
}

}  // namespace render
