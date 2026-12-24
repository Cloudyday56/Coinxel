#include "exchange_scene.hpp"

#include <algorithm>
#include <cmath>

#include "text.hpp"
#include "toolkit.hpp"

namespace render {
namespace {

constexpr int kMaxCoins = 160;       // most coins drawn in a pile
constexpr int kMaxCrates = 27;
constexpr int kMaxFlyingCoins = 12;
constexpr int kMaxFlyingCrates = 8;
constexpr float kShowTrade = 2.2f;   // seconds that BUYER and SELLER stay up

constexpr Vector3 kCounter = { 0.0f, 1.25f, 0.7f };   // front of the stall

// Sam's side mirrors yours through the middle of the island.
Vector3 onSide(int trader, Vector3 p)
{
    return trader == ExchangeScene::kYou ? p : Vector3{ -p.x, p.y, -p.z };
}

// Stacks of 10 coins, four stacks to a row.
Vector3 coinSlot(int trader, int index)
{
    index = std::clamp(index, 0, kMaxCoins - 1);
    const int stack = index / 10;
    return onSide(trader, { -4.8f + 0.8f * (float)(stack % 4),
                            0.08f + 0.145f * (float)(index % 10),
                            0.3f + 0.8f * (float)(stack / 4) });
}

// Crates fill a 3x3 square, then stack upward.
Vector3 crateSlot(int trader, int index)
{
    index = std::clamp(index, 0, kMaxCrates - 1);
    return onSide(trader, { -3.0f + 0.8f * (float)(index % 3),
                            0.34f + 0.7f * (float)(index / 9),
                            3.2f + 0.8f * (float)((index / 3) % 3) });
}

// Along an arc from a to b. t runs from 0 to 1.
Vector3 arc(Vector3 a, Vector3 b, float t, float height)
{
    const float eased = t * t * (3.0f - 2.0f * t);
    return { a.x + (b.x - a.x) * eased,
             a.y + (b.y - a.y) * eased + std::sin(t * PI) * height,
             a.z + (b.z - a.z) * eased };
}

}  // namespace

ExchangeScene::ExchangeScene()
{
    shader_ = loadLitShader();
    island_ = loadModel("exchange.glb", shader_);
    market_ = loadModel("market.glb", shader_);
    coin_ = loadModel("coin.glb", shader_);
    crate_ = loadModel("crate.glb", shader_);
}

ExchangeScene::~ExchangeScene()
{
    for (Model* model : { &island_, &market_, &coin_, &crate_ })
    {
        UnloadModel(*model);
    }
    UnloadShader(shader_);
}

void ExchangeScene::onTrade(const Trade& t)
{
    const int seller = 1 - t.buyer;

    // Coins: buyer -> market -> seller.
    const int coins = std::clamp(coinsFor(t.total), 1, kMaxFlyingCoins);
    for (int i = 0; i < coins; ++i)
    {
        flights_.push_back({ Item::Coin, coinSlot(t.buyer, coinsFor(t.buyerAfter.cash) + i),
                             coinSlot(seller, coinsFor(t.sellerAfter.cash) - coins + i),
                             0.06f * (float)i, 1.4f, seller, true, t.sellerGain > 0 });
    }

    // Crates: seller -> market -> buyer, a little later so the two streams cross.
    const int crates = std::min(t.quantity, kMaxFlyingCrates);
    for (int i = 0; i < crates; ++i)
    {
        flights_.push_back({ Item::Crate, crateSlot(seller, (int)t.sellerAfter.shares + i),
                             crateSlot(t.buyer, (int)t.buyerAfter.shares - crates + i),
                             0.3f + 0.08f * (float)i, 1.4f, t.buyer, true });
    }

    popups_.push_back({ t.buyer, "Paid " + sim::formatDollars(t.total), DARKBLUE });
    if (t.sellerGain > 0)
    {
        popups_.push_back({ seller, "+" + sim::formatDollars(t.sellerGain) + " gain!", DARKGREEN });
    }
    else if (t.sellerGain < 0)
    {
        popups_.push_back({ seller, sim::formatDollars(t.sellerGain) + " loss", MAROON });
    }
    else
    {
        popups_.push_back({ seller, "Broke even", DARKGRAY });
    }
    buyer_ = t.buyer;
    tradeAge_ = 0.0f;
}

void ExchangeScene::onDeposit(int trader, sim::Cents amount, sim::Cents cashAfter)
{
    const int count = coinsFor(amount);
    for (int i = 0; i < count; ++i)
    {
        const Vector3 to = coinSlot(trader, coinsFor(cashAfter) - count + i);
        flights_.push_back({ Item::Coin, { to.x, to.y + 6.0f, to.z }, to,
                             0.02f * (float)i, 0.5f, trader, false });
    }
    popups_.push_back({ trader, "+" + sim::formatDollars(amount) + " added", DARKBLUE });
}

void ExchangeScene::reset()
{
    flights_.clear();
    popups_.clear();
    buyer_ = -1;
}

void ExchangeScene::update(float seconds)
{
    for (Flight& flight : flights_) flight.age += seconds;
    for (Popup& popup : popups_) popup.age += seconds;
    std::erase_if(flights_, [](const Flight& f) { return f.age >= f.delay + f.duration; });
    std::erase_if(popups_, [](const Popup& p) { return p.age >= kShowTrade; });

    tradeAge_ += seconds;
    if (tradeAge_ >= kShowTrade) buyer_ = -1;
}

int ExchangeScene::incoming(Item item, int trader) const
{
    return static_cast<int>(std::count_if(flights_.begin(), flights_.end(),
        [item, trader](const Flight& f) { return f.receiver == trader && f.item == item; }));
}

void ExchangeScene::drawItem(Item item, Vector3 position, float spin) const
{
    const Model& model = (item == Item::Coin) ? coin_ : crate_;
    DrawModelEx(model, position, { 1.0f, 0.0f, 0.0f }, spin, { 1.0f, 1.0f, 1.0f }, WHITE);
}

void ExchangeScene::draw3D(const Holdings (&traders)[2]) const
{
    DrawModel(island_, { 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
    DrawModel(market_, { 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);

    for (int trader : { kYou, kSam })
    {
        const int coins = std::min(coinsFor(traders[trader].cash), kMaxCoins)
                          - incoming(Item::Coin, trader);
        for (int i = 0; i < coins; ++i) drawItem(Item::Coin, coinSlot(trader, i), 0.0f);

        const int crates = std::min((int)traders[trader].shares, kMaxCrates)
                           - incoming(Item::Crate, trader);
        for (int i = 0; i < crates; ++i) drawItem(Item::Crate, crateSlot(trader, i), 0.0f);
    }

    for (const Flight& f : flights_)
    {
        const float t = std::clamp((f.age - f.delay) / f.duration, 0.0f, 1.0f);
        if (t <= 0.0f && !f.viaMarket) continue;   // not yet falling

        Vector3 position;
        if (!f.viaMarket) position = arc(f.from, f.to, t, 0.0f);
        else if (t < 0.5f) position = arc(f.from, kCounter, t * 2.0f, 2.2f);
        else position = arc(kCounter, f.to, t * 2.0f - 1.0f, 2.2f);
        drawItem(f.item, position, f.viaMarket ? t * 720.0f : 0.0f);

        if (f.sparkle && t > 0.5f)   // sparkles on the way to a happy seller
        {
            for (int i = 0; i < 3; ++i)
            {
                const float angle = f.age * 9.0f + (float)i * 2.1f;
                DrawCube({ position.x + 0.5f * std::cos(angle),
                           position.y + 0.3f * std::sin(angle * 1.7f),
                           position.z + 0.5f * std::sin(angle) },
                         0.09f, 0.09f, 0.09f, Color{ 190, 255, 120, 255 });
            }
        }
    }
}

void ExchangeScene::drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                               const Holdings (&traders)[2]) const
{
    // The price tag floating over the market, with an arrow for the last move.
    const Color color = lastChange > 0 ? DARKGREEN : lastChange < 0 ? MAROON : DARKGRAY;
    const std::string priceText = "1 share: " + sim::formatDollars(price);
    Vector2 top = GetWorldToScreen({ 0.0f, 4.5f, 0.0f }, camera);
    top.y = std::max(top.y, 108.0f);   // stay clear of the page's view buttons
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

    for (int trader : { kYou, kSam })
    {
        std::string name = trader == kYou ? "YOU" : "SAM";
        if (buyer_ >= 0) name += buyer_ == trader ? " - BUYER" : " - SELLER";
        drawTag(camera, onSide(trader, { -4.9f, 0.2f, 4.9f }), name, 22,
                trader == kYou ? DARKBLUE : DARKPURPLE);

        const int hidden = coinsFor(traders[trader].cash) - kMaxCoins;
        if (hidden > 0)
        {
            drawTag(camera, coinSlot(trader, kMaxCoins - 1), "+" + std::to_string(hidden) + " coins",
                    20, DARKGRAY, 20.0f);
        }
        if (traders[trader].shares > kMaxCrates)
        {
            drawTag(camera, crateSlot(trader, kMaxCrates - 1),
                    "+" + std::to_string(traders[trader].shares - kMaxCrates) + " shares",
                    20, DARKGRAY, 30.0f);
        }
    }

    // Messages rise and fade above each trader; ones made together stack.
    for (std::size_t i = 0; i < popups_.size(); ++i)
    {
        const Popup& p = popups_[i];
        int below = 0;
        for (std::size_t j = 0; j < i; ++j)
        {
            if (popups_[j].trader == p.trader && popups_[j].age - p.age < 0.05f) ++below;
        }
        drawTag(camera, onSide(p.trader, { -3.0f, 2.4f, 2.0f }), p.text, 26,
                Fade(p.color, std::min(1.0f, kShowTrade - p.age)), p.age * 30.0f + 36.0f * (float)below);
    }
}

}  // namespace render
