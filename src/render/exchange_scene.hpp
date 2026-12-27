#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "money.hpp"
#include "raylib.h"

namespace render {

// An option you hold or have sold, as the scene shows it.
struct Ticket
{
    bool call;
    bool written;
};

// What one trader's piles show.
struct Holdings
{
    sim::Cents cash;
    std::int64_t shares;   // negative: shares owed to the lender
    std::vector<Ticket> tickets = {};   // one for each option (only you have any)
    sim::Cents aside = 0;   // part of the cash, held at the exchange for futures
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

    // The stalls that can be clicked, and which one a ray from the camera hits.
    enum class Stall { None, Options, Futures };
    static Stall stallAt(Ray ray);

    void onTrade(const Trade& trade);
    // The lender buying back everything a trader owes.
    struct ForcedCover
    {
        int trader;
        int quantity;
        sim::Cents total;
        sim::Cents gain;           // normally a loss
        Holdings after;
        std::vector<Ticket> boughtBack = {};   // written options closed by force
        sim::Cents optionTotal = 0;            // and what that cost
        int futures = 0;                       // futures contracts closed
        sim::Cents released = 0;               // deposit that goes back to your pile
    };

    // Something happening to some of your options.
    struct OptionNews
    {
        std::vector<Ticket> tickets;   // the ones concerned
        bool arriving;                 // from the desk to you; otherwise back to it
        sim::Cents money;              // paid to you, or by you when negative
        std::string message;
        Holdings after;
    };

    void onOption(const OptionNews& news);

    // Something happening with your futures.
    struct FuturesNews
    {
        sim::Cents money;       // paid to you by the exchange, or by you when negative
        sim::Cents aside;       // moved from your pile into the deposit, or back when negative
        std::string message;
        Holdings after;
        bool daily = false;     // the daily payment: its message replaces yesterday's
    };

    void onFutures(const FuturesNews& news);

    void onForcedCover(const ForcedCover& call);
    void onDeposit(int trader, sim::Cents amount, sim::Cents cashAfter);
    void reset();
    void update(float seconds);

    // Call draw3D between BeginMode3D and EndMode3D, and drawLabels after it.
    void draw3D(const Holdings (&traders)[2]) const;
    void drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                    const Holdings (&traders)[2]) const;

private:
    enum class Item { Coin, Crate, Owed, Call, Put, SoldCall, SoldPut };
    static Item itemFor(Ticket ticket);

    struct Flight
    {
        Item item;
        Vector3 from;
        Vector3 to;
        float delay;
        float duration;
        int receiver;           // whose pile (or the deposit) hides it until it lands
        bool viaMarket;         // false: it simply falls from above
        bool sparkle = false;   // part of a sale that made a profit
        float age = 0.0f;
        float lift = 0.0f;      // height of the arc when not via the market
    };

    struct Popup
    {
        int trader;
        std::string text;
        Color color;
        sim::Cents added = 0;   // above zero for "money added" messages
        float age = 0.0f;
        bool daily = false;     // a daily futures payment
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
    Model desks_[kThemes]{};    // where options come from
    Model exchanges_[kThemes]{}; // where futures are settled
    Model tickets_[4]{};       // call, put, sold call, sold put
    std::vector<Flight> flights_;
    std::vector<Popup> popups_;
    int buyer_ = -1;            // of the latest trade, while it is being shown
    float tradeAge_ = 0.0f;
    float alarm_ = 0.0f;        // seconds left of the red margin call flash
};

}  // namespace render
