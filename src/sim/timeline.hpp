#pragma once

#include <cstdint>
#include <variant>
#include <vector>

#include "money.hpp"
#include "options.hpp"
#include "portfolio.hpp"

namespace sim {

// What happens on a day, described from your side: when you buy, the other trader
// sells to you, and the other way round. An Action is exactly one of these three.
struct Buy { int quantity = 1; };
struct Sell { int quantity = 1; };
struct Deposit { Cents amount; bool toOther = false; };
// Options are only yours to trade; the other side is an "option desk".
// Buying one costs the premium. Writing (selling) one earns it, and you owe the payout.
struct OpenOption
{
    bool call;
    bool written;
    Cents strike;
    int days;           // from the day it is opened to expiry
    int quantity = 1;
};
struct CloseOption { int option; };   // sell it back, or buy back one you wrote
struct Exercise { int option; };      // use one you bought, for its payout in cash
// 'option' is the id of the OpenOption event.

// A future is a deal on the price with no premium: every day the change in price
// is paid between you and the "exchange". Bought, you gain when the price rises;
// sold, when it falls. One contract covers one share.
struct OpenFuture
{
    bool sold;
    int days;           // from the day it is opened to the day it ends
    int quantity = 1;
};
struct CloseFuture { int future; };   // the id of the OpenFuture event
using Action = std::variant<Buy, Sell, Deposit, OpenOption, CloseOption, Exercise, OpenFuture, CloseFuture>;

struct Event
{
    int day;
    Action action;
    int id;   // lets one particular event be removed
};

// Why a trade could not happen.
enum class Refusal { None, BuyerCash, SellerShares, Margin, TooLate, NotHeld, Worthless,
                     Reserved };   // the cash is there, but set aside for futures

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
    Cents amount;               // what an option action paid you (negative: you paid);
                                // for CloseFuture, what those contracts earned in all
};

// An option that is still open.
struct OptionHolding
{
    int id;
    OptionTerms terms;
    bool written;
    int quantity;
    int opened;        // the day
    Cents paid;        // premium for all of them: paid, or received if written
};

// Futures contracts that are still open.
struct FutureHolding
{
    int id;
    bool sold;
    int quantity;
    int opened;        // the day
    int expiry;        // the day they end, after that day's payment
    Cents entry;       // the price when opened
    Cents earned;      // paid to you so far (negative: by you)
};

// Futures reaching their last day.
struct FutureEnd
{
    int day;
    FutureHolding future;
    Cents price;
};

// An option reaching the end of its life. A profitable one is exercised for you.
struct Settlement
{
    int day;           // the first day it is gone: the one after expiry
    OptionHolding option;
    Cents price;       // the share price at expiry
    Cents amount;      // cash to you (negative when you wrote it); 0 if it expired worthless
    Cents gain;
    Cents cashAfter;
};

// Closing everything you owe by force: borrowed shares and written options.
struct MarginCall
{
    int day;
    std::int64_t shares;   // how many were bought back
    Cents price;
    Cents gain;            // your realized gain, normally a loss
    Cents cashAfter;       // can be negative: a debt
    int options;           // written options bought back
    Cents cost;            // paid for the shares and the options together
    int futures = 0;       // contracts closed (their losses were already paid day by day)
};

// Prices at which a margin call would happen with today's holdings; 0 if none.
struct MarginLines
{
    Cents above = 0;
    Cents below = 0;
};

// The lowest price at which a short position is closed by force, or 0 when not short.
Cents marginCallPrice(const Portfolio& portfolio);

struct Replay
{
    Portfolio portfolio;   // yours
    Portfolio other;       // the trader you deal with
    std::vector<Outcome> outcomes;
    std::vector<MarginCall> calls;
    std::vector<OptionHolding> options;       // still open after the last day replayed
    std::vector<Settlement> settlements;
    std::vector<FutureHolding> futures;       // still open after the last day replayed
    std::vector<FutureEnd> futureEnds;
    Cents futuresToday = 0;                   // the daily payment on the last day replayed
    Cents setAside = 0;                       // your cash that is held as the futures deposit
};

// The starting position of both traders.
struct Settings
{
    static constexpr Cents kMaxCash = 1'000'000'000;   // $10,000,000.00
    static constexpr std::int64_t kMaxShares = 200;

    Cents yourCash = 100'000;
    Cents otherCash = 300'000;
    std::int64_t otherShares = 20;   // bought earlier, at the starting price
    int jumpiness = 2;               // percent a day; makes options dearer

    static constexpr int kMaxJumpiness = 10;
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
    // Futures. The deposit is part of your cash that cannot be spent on anything else.
    static constexpr int kFuturesDepositPercent = 10;  // of the value controlled, to open
    static constexpr int kFuturesKeepPercent = 5;      // cash below this closes them
    // Options. They must expire by the second to last day, so the result can be seen.
    static constexpr int kMaxExpiry = kDays - 2;
    static constexpr int kMaxOptionDays = 20;
    bool restore(Settings settings, const std::vector<Cents>& prices, const std::vector<Placed>& events);

    // Moves one day's price by 'delta'. Days within 'radius' follow partway.
    void nudge(int day, Cents delta, int radius = 4);

    // Freehand drawing: sets every day from one point to the other along a straight line.
    void paint(int fromDay, Cents fromPrice, int toDay, Cents toPrice);

    int add(int day, Action action);   // returns the new event's id
    bool remove(int id);                // also removes later actions on that option or future
    bool undo();                       // removes the most recently added event

    // Applies every event up to and including 'day', in date order.
    // A trade needs cash on one side and shares on the other. You (not the other
    // trader) may sell shares you do not have: see the margin rules below.
    Replay replay(int day) const;

    // What one option is worth on a day.
    Cents optionValue(const OptionTerms& terms, int day) const;
    MarginLines marginLines(const Replay& replay, int day) const;

private:
    Refusal openOption(Replay& replay, int id, const OpenOption& open, int today) const;
    Refusal openFuture(Replay& replay, int id, const OpenFuture& open, int today) const;
    void payFutures(Replay& replay, int today) const;

    std::vector<Cents> prices_;
    std::vector<Event> events_;   // in the order they were added, which makes undo easy
    int nextId_ = 1;
    Settings settings_;
};

}  // namespace sim
