#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "money.hpp"
#include "raylib.h"

namespace render {

// What one trader's piles show.
struct Holdings
{
    sim::Cents cash;
    std::int64_t shares;
};

// Two traders with a market between them. It only shows what happened;
// it never changes money or shares.
class ExchangeScene
{
public:
    static constexpr int kYou = 0;
    static constexpr int kSam = 1;

    ExchangeScene();    // loads models, so the window must already be open
    ~ExchangeScene();
    ExchangeScene(const ExchangeScene&) = delete;
    ExchangeScene& operator=(const ExchangeScene&) = delete;

    struct Trade
    {
        int buyer;                 // kYou or kSam; the other one sells
        sim::Cents total;          // money that changes hands
        int quantity;
        sim::Cents sellerGain;
        Holdings buyerAfter;
        Holdings sellerAfter;
    };

    void onTrade(const Trade& trade);
    void onDeposit(int trader, sim::Cents amount, sim::Cents cashAfter);
    void reset();
    void update(float seconds);

    // Call draw3D between BeginMode3D and EndMode3D, and drawLabels after it.
    void draw3D(const Holdings (&traders)[2]) const;
    void drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                    const Holdings (&traders)[2]) const;

private:
    enum class Item { Coin, Crate };

    struct Flight
    {
        Item item;
        Vector3 from;
        Vector3 to;
        float delay;
        float duration;
        int receiver;           // hidden from their pile until it lands
        bool viaMarket;         // false: it simply falls from above
        bool sparkle = false;   // part of a sale that made a profit
        float age = 0.0f;
    };

    struct Popup
    {
        int trader;
        std::string text;
        Color color;
        float age = 0.0f;
    };

    int incoming(Item item, int trader) const;
    void drawItem(Item item, Vector3 position, float spin) const;

    Shader shader_{};
    Model island_{};
    Model market_{};
    Model coin_{};
    Model crate_{};
    std::vector<Flight> flights_;
    std::vector<Popup> popups_;
    int buyer_ = -1;            // of the latest trade, while it is being shown
    float tradeAge_ = 0.0f;
};

}  // namespace render
