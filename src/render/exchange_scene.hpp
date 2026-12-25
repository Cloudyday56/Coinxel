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
    std::int64_t shares;   // negative: shares owed to the lender
};

// Two traders with a market between them. It only shows what happened;
// it never changes money or shares.
class ExchangeScene
{
public:
    static constexpr int kYou = 0;
    static constexpr int kSam = 1;

    // Scenery to choose from: Light (a toy game board) or Dark (under a starry sky).
    static constexpr int kThemes = 2;
    void setTheme(int theme);
    void drawBackground() const;   // call before BeginMode3D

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
        sim::Cents buyerGain;      // only when the buyer is returning borrowed shares
        Holdings buyerAfter;
        Holdings sellerAfter;
    };

    static float mountainHeight(sim::Cents cash);   // how tall that much money stands

    void onTrade(const Trade& trade);
    // The lender buying back everything a trader owes.
    struct ForcedCover
    {
        int trader;
        int quantity;
        sim::Cents total;
        sim::Cents gain;           // normally a loss
        Holdings after;
    };

    void onForcedCover(const ForcedCover& call);
    void onDeposit(int trader, sim::Cents amount, sim::Cents cashAfter);
    void reset();
    void update(float seconds);

    // Call draw3D between BeginMode3D and EndMode3D, and drawLabels after it.
    void draw3D(const Holdings (&traders)[2]) const;
    void drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                    const Holdings (&traders)[2]) const;

private:
    enum class Item { Coin, Crate, Owed };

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
        sim::Cents added = 0;   // above zero for "money added" messages
        float age = 0.0f;
    };

    int incoming(Item item, int trader) const;
    void drawItem(Item item, Vector3 position, float spin) const;

    Shader shader_{};
    Model floors_[kThemes]{};
    int theme_ = 0;
    Model markets_[kThemes]{};
    Model coin_{};
    Model crate_{};
    Model owed_{};             // outline of a borrowed share
    Model vault_{};            // where the lender keeps shares
    std::vector<Flight> flights_;
    std::vector<Popup> popups_;
    int buyer_ = -1;            // of the latest trade, while it is being shown
    float tradeAge_ = 0.0f;
    float alarm_ = 0.0f;        // seconds left of the red margin call flash
};

}  // namespace render
