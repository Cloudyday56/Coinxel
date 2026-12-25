#pragma once

#include <cstdint>
#include <variant>
#include <vector>

#include "money.hpp"
#include "portfolio.hpp"

namespace sim {

// What happens on a day, described from your side: when you buy, the other trader
// sells to you, and the other way round. An Action is exactly one of these three.
struct Buy { int quantity = 1; };
struct Sell { int quantity = 1; };
struct Deposit { Cents amount; bool toOther = false; };
using Action = std::variant<Buy, Sell, Deposit>;

struct Event
{
    int day;
    Action action;
    int id;   // lets one particular event be removed
};

// Why a trade could not happen.
enum class Refusal { None, BuyerCash, SellerShares, Margin };

// What happened to one event when it was replayed.
struct Outcome
{
    Event event;
    bool applied;               // trades happen in full or not at all
    Refusal refusal;
    Cents price;                // that day's price per share
    Cents gain;                 // your realized gain from this event
    Cents otherGain;            // the other trader's
    Cents cashAfter;
    std::int64_t sharesAfter;
    Cents otherCashAfter;
    std::int64_t otherSharesAfter;
};

// The lender buying back every share you owe, because the price rose too far.
struct MarginCall
{
    int day;
    std::int64_t shares;   // how many were bought back
    Cents price;
    Cents gain;            // your realized gain, normally a loss
    Cents cashAfter;       // can be negative: a debt
};

// The lowest price at which a short position is closed by force, or 0 when not short.
Cents marginCallPrice(const Portfolio& portfolio);

struct Replay
{
    Portfolio portfolio;   // yours
    Portfolio other;       // the trader you deal with
    std::vector<Outcome> outcomes;
    std::vector<MarginCall> calls;
};

// The starting position of both traders.
struct Settings
{
    static constexpr Cents kMaxCash = 1'000'000'000;   // $10,000,000.00
    static constexpr std::int64_t kMaxShares = 200;

    Cents yourCash = 100'000;
    Cents otherCash = 300'000;
    std::int64_t otherShares = 20;   // bought earlier, at the starting price
};

// The overall path a new curve follows. All of them start at $100.
enum class Shape { Random, Rising, Falling, Dip, Peak, Waves, Flat };
constexpr int kShapeCount = 7;

// An event before it is added to a timeline.
struct Placed
{
    int day;
    Action action;
};

// One price per day plus the events placed on those days. Cash and shares are
// never stored: they are recalculated by replaying the events, so editing a
// price or adding a trade in the past always gives correct numbers.
class Timeline
{
public:
    static constexpr int kDays = 60;
    // The world's price limits are far wider than the random walk's: this is a sandbox.
    static constexpr Cents kMinPrice = 100;                // $1.00
    static constexpr Cents kMaxPrice = 100'000'000;        // $1,000,000.00

    explicit Timeline(std::uint64_t seed);

    Cents price(int day) const { return prices_[static_cast<std::size_t>(day)]; }
    void regenerate(std::uint64_t seed, Shape shape = Shape::Random);   // events are kept

    const Settings& settings() const { return settings_; }
    void setSettings(Settings settings);   // out-of-range values are clamped

    // Replaces the whole world, for example from a shared link. That data can be
    // anything, so it is all checked first: on false, nothing has changed.
    static constexpr std::size_t kMaxEvents = 200;
    static constexpr int kMaxQuantity = 99;
    static constexpr Cents kDepositAmount = 100'000;   // $1,000.00
    // Short selling. "Equity" is your cash minus the cost of buying back what you owe.
    static constexpr int kOpenMarginPercent = 50;      // of the value owed, to sell short
    static constexpr int kKeepMarginPercent = 30;      // below this, the lender steps in
    bool restore(Settings settings, const std::vector<Cents>& prices, const std::vector<Placed>& events);

    // Moves one day's price by 'delta'. Days within 'radius' follow partway.
    void nudge(int day, Cents delta, int radius = 4);

    // Freehand drawing: sets every day from one point to the other along a straight line.
    void paint(int fromDay, Cents fromPrice, int toDay, Cents toPrice);

    int add(int day, Action action);   // returns the new event's id
    bool remove(int id);
    bool undo();                       // removes the most recently added event

    // Applies every event up to and including 'day', in date order.
    // A trade needs cash on one side and shares on the other. You (not the other
    // trader) may sell shares you do not have: see the margin rules below.
    Replay replay(int day) const;

private:
    std::vector<Cents> prices_;
    std::vector<Event> events_;   // in the order they were added, which makes undo easy
    int nextId_ = 1;
    Settings settings_;
};

}  // namespace sim
