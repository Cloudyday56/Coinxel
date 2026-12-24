#pragma once

#include <cstdint>
#include <variant>
#include <vector>

#include "money.hpp"
#include "portfolio.hpp"

namespace sim {

// What a trader can do on a day. An Action is exactly one of these three.
struct Buy { int quantity = 1; };
struct Sell { int quantity = 1; };
struct Deposit { Cents amount; };
using Action = std::variant<Buy, Sell, Deposit>;

struct Event
{
    int day;
    Action action;
    int id;   // lets one particular event be removed
};

// What happened to one event when it was replayed.
struct Outcome
{
    Event event;
    bool applied;               // false: not enough cash, or not enough shares
    Cents price;                // that day's price per share
    Cents gain;                 // realized gain of a sale, otherwise 0
    Cents cashAfter;
    std::int64_t sharesAfter;
};

struct Replay
{
    Portfolio portfolio;
    std::vector<Outcome> outcomes;
};

// One price per day plus the events placed on those days. Cash and shares are
// never stored: they are recalculated by replaying the events, so editing a
// price or adding a trade in the past always gives correct numbers.
class Timeline
{
public:
    static constexpr int kDays = 60;

    explicit Timeline(std::uint64_t seed);

    Cents price(int day) const { return prices_[static_cast<std::size_t>(day)]; }
    void regenerate(std::uint64_t seed);   // a new curve; events are kept

    // Moves one day's price by 'delta'. Days within 'radius' follow partway.
    void nudge(int day, Cents delta, int radius = 4);

    int add(int day, Action action);   // returns the new event's id
    bool remove(int id);
    bool undo();                       // removes the most recently added event
    bool hasEvents() const { return !events_.empty(); }

    // Applies every event up to and including 'day', in date order.
    // A trade happens in full or not at all.
    Replay replay(int day) const;

private:
    std::vector<Cents> prices_;
    std::vector<Event> events_;   // in the order they were added, which makes undo easy
    int nextId_ = 1;
};

}  // namespace sim
