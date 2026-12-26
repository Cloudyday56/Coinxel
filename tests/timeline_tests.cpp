#include <catch2/catch_test_macros.hpp>

#include "calendar.hpp"
#include "timeline.hpp"

using sim::Buy;
using sim::Cents;
using sim::Deposit;
using sim::Sell;
using sim::Timeline;

// Sets one day's price exactly (nudge applies the full change to the chosen day).
static void setPrice(Timeline& t, int day, Cents price)
{
    t.nudge(day, price - t.price(day));
}

TEST_CASE("trading days skip weekends")
{
    REQUIRE(sim::tradingDate(0) == "Mon, Jan 4");
    REQUIRE(sim::tradingDate(4) == "Fri, Jan 8");
    REQUIRE(sim::tradingDate(5) == "Mon, Jan 11");
    REQUIRE(sim::tradingDate(20) == "Mon, Feb 1");
}

TEST_CASE("dragging a day moves its neighbours partway and leaves far days alone")
{
    Timeline t{ 42 };
    const Cents at = t.price(20);
    const Cents near = t.price(22);
    const Cents edge = t.price(25);

    t.nudge(20, 1'000, 4);

    REQUIRE(t.price(20) == at + 1'000);
    REQUIRE(t.price(22) == near + 600);
    REQUIRE(t.price(25) == edge);
}

TEST_CASE("buy low, sell high")
{
    Timeline t{ 42 };
    setPrice(t, 10, 8'000);
    setPrice(t, 30, 12'000);
    t.add(10, Buy{});
    t.add(30, Sell{});

    REQUIRE(t.replay(9).portfolio.shares() == 0);
    REQUIRE(t.replay(10).portfolio.cash() == 92'000);
    REQUIRE(t.replay(59).portfolio.realized() == 4'000);
    REQUIRE(t.replay(59).portfolio.cash() == 104'000);
}

TEST_CASE("editing a price recalculates past trades")
{
    Timeline t{ 42 };
    setPrice(t, 10, 8'000);
    setPrice(t, 30, 12'000);
    t.add(10, Buy{});
    t.add(30, Sell{});

    setPrice(t, 30, 7'000);

    REQUIRE(t.replay(59).portfolio.realized() == -1'000);
}

TEST_CASE("events happen in date order, not the order they were added")
{
    Timeline t{ 42 };
    setPrice(t, 10, 8'000);
    setPrice(t, 20, 9'000);
    t.add(20, Sell{});
    t.add(10, Buy{});   // added second, happens first

    const auto replay = t.replay(59);
    REQUIRE(replay.outcomes.size() == 2);
    REQUIRE(replay.outcomes[0].event.day == 10);
    REQUIRE(replay.portfolio.realized() == 1'000);
    REQUIRE(replay.portfolio.shares() == 0);
}

TEST_CASE("undo removes the most recently added event")
{
    Timeline t{ 42 };
    t.add(20, Deposit{ 100'000 });
    t.add(10, Buy{});

    REQUIRE(t.undo());
    REQUIRE(t.replay(59).portfolio.shares() == 0);
    REQUIRE(t.replay(59).portfolio.deposited() == 200'000);
    REQUIRE(t.undo());
    REQUIRE_FALSE(t.undo());
}

TEST_CASE("money added later is not there earlier")
{
    Timeline t{ 42 };
    t.add(20, Deposit{ 100'000 });

    REQUIRE(t.replay(19).portfolio.cash() == 100'000);
    REQUIRE(t.replay(20).portfolio.cash() == 200'000);
    REQUIRE(t.replay(20).portfolio.totalProfit(t.price(20)) == 0);
}

TEST_CASE("a trade of several shares happens in full or not at all")
{
    Timeline t{ 42 };
    setPrice(t, 10, 10'000);
    setPrice(t, 20, 11'000);
    t.add(10, Buy{ 3 });
    t.add(20, Sell{ 50 });  // the other trader cannot pay for this many

    auto replay = t.replay(59);
    REQUIRE(replay.outcomes[0].applied);
    REQUIRE_FALSE(replay.outcomes[1].applied);
    REQUIRE(replay.portfolio.shares() == 3);

    t.add(10, Buy{ 50 });   // $5,000 is more than the cash
    REQUIRE(t.replay(10).portfolio.shares() == 3);

    t.add(20, Sell{ 3 });
    REQUIRE(t.replay(59).portfolio.realized() == 3'000);
}

TEST_CASE("one chosen event can be removed")
{
    Timeline t{ 42 };
    const int first = t.add(10, Buy{});
    t.add(20, Buy{});

    REQUIRE(t.remove(first));
    REQUIRE_FALSE(t.remove(first));
    REQUIRE(t.replay(59).outcomes.size() == 1);
    REQUIRE(t.replay(59).outcomes[0].event.day == 20);
}

TEST_CASE("a trade moves money one way and shares the other")
{
    Timeline t{ 42 };
    setPrice(t, 10, 12'000);
    t.add(10, Buy{ 5 });

    const auto replay = t.replay(10);
    REQUIRE(replay.portfolio.cash() == 40'000);
    REQUIRE(replay.portfolio.shares() == 5);
    REQUIRE(replay.other.cash() == 360'000);
    REQUIRE(replay.other.shares() == 15);
    // The other trader paid $100 a share earlier, so selling at $120 is a gain.
    REQUIRE(replay.other.realized() == 10'000);
    REQUIRE(replay.portfolio.realized() == 0);
}

TEST_CASE("a trade needs the other side to have enough")
{
    Timeline t{ 42 };
    setPrice(t, 10, 1'000);
    t.add(10, Buy{ 21 });   // the other trader only has 20 shares

    const auto replay = t.replay(10);
    REQUIRE_FALSE(replay.outcomes[0].applied);
    REQUIRE(replay.outcomes[0].refusal == sim::Refusal::SellerShares);
    REQUIRE(replay.portfolio.cash() == 100'000);
    REQUIRE(replay.other.shares() == 20);
}

TEST_CASE("the other trader starts with no profit and can be given money")
{
    Timeline t{ 42 };
    REQUIRE(t.replay(0).other.totalProfit(t.price(0)) == 0);

    t.add(5, Deposit{ 100'000, true });
    const auto replay = t.replay(5);
    REQUIRE(replay.other.cash() == 400'000);
    REQUIRE(replay.portfolio.cash() == 100'000);
    REQUIRE(replay.other.totalProfit(t.price(0)) == 0);
}

TEST_CASE("world settings change where both traders start")
{
    Timeline t{ 42 };
    t.setSettings({ 500'000, 0, 5 });

    const auto replay = t.replay(0);
    REQUIRE(replay.portfolio.cash() == 500'000);
    REQUIRE(replay.other.shares() == 5);
    REQUIRE(replay.portfolio.totalProfit(t.price(0)) == 0);

    t.setSettings({ -1, 99'999'999'999, 5'000 });
    REQUIRE(t.settings().yourCash == 0);
    REQUIRE(t.settings().otherCash == sim::Settings::kMaxCash);
    REQUIRE(t.settings().otherShares == sim::Settings::kMaxShares);
}

TEST_CASE("every curve shape starts at $100 and stays in range")
{
    for (int shape = 0; shape < sim::kShapeCount; ++shape)
    {
        Timeline t{ 42 };
        t.regenerate(7, static_cast<sim::Shape>(shape));
        REQUIRE(t.price(0) == 10'000);
        for (int day = 0; day < Timeline::kDays; ++day)
        {
            REQUIRE(t.price(day) >= 1'000);
            REQUIRE(t.price(day) <= 30'000);
        }
    }
}

TEST_CASE("shapes go where their names say")
{
    Timeline t{ 42 };
    t.regenerate(42, sim::Shape::Rising);
    REQUIRE(t.price(59) > t.price(0) + 3'000);
    t.regenerate(42, sim::Shape::Dip);
    REQUIRE(t.price(29) < t.price(0));
    REQUIRE(t.price(29) < t.price(59));
    t.regenerate(42, sim::Shape::Flat);
    REQUIRE(t.price(59) == 10'000);
}

TEST_CASE("a saved world can be restored")
{
    const std::vector<Cents> prices(Timeline::kDays, 12'000);
    Timeline t{ 42 };

    REQUIRE(t.restore({ 500'000, 100'000, 3 }, prices, { { 4, Buy{ 2 } }, { 9, Sell{ 1 } } }));
    REQUIRE(t.price(30) == 12'000);
    REQUIRE(t.replay(59).portfolio.shares() == 1);
}

TEST_CASE("bad shared data is rejected and changes nothing")
{
    const std::vector<Cents> prices(Timeline::kDays, 12'000);
    Timeline t{ 42 };
    const Cents before = t.price(30);

    std::vector<Cents> tooCheap = prices;
    tooCheap[3] = 1;
    REQUIRE_FALSE(t.restore({}, tooCheap, {}));
    REQUIRE_FALSE(t.restore({}, { 12'000 }, {}));                           // too few days
    REQUIRE_FALSE(t.restore({ -5, 0, 0 }, prices, {}));                     // negative cash
    REQUIRE_FALSE(t.restore({}, prices, { { 60, Buy{ 1 } } }));             // no such day
    REQUIRE_FALSE(t.restore({}, prices, { { 1, Buy{ 1'000'000 } } }));      // absurd quantity
    REQUIRE_FALSE(t.restore({}, prices, { { 1, Deposit{ 5 } } }));          // odd deposit
    REQUIRE(t.price(30) == before);
    REQUIRE_FALSE(t.replay(59).portfolio.shares() > 0);
}

TEST_CASE("freehand drawing sets the days between two points")
{
    Timeline t{ 42 };
    t.paint(10, 10'000, 14, 50'000);
    REQUIRE(t.price(10) == 10'000);
    REQUIRE(t.price(12) == 30'000);
    REQUIRE(t.price(14) == 50'000);

    t.paint(20, 7'000, 18, 9'000);   // right to left works too
    REQUIRE(t.price(18) == 9'000);
    REQUIRE(t.price(19) == 8'000);
}

TEST_CASE("prices can go to extremes and trades stay exact")
{
    Timeline t{ 42 };
    t.paint(5, 100, 5, 100);                                    // $1
    t.paint(9, Timeline::kMaxPrice, 9, Timeline::kMaxPrice * 5);   // clamped to $1,000,000
    REQUIRE(t.price(9) == Timeline::kMaxPrice);

    t.add(5, Buy{ 20 });    // $20 for all of Sam's shares
    t.add(9, Sell{ 1 });    // Sam cannot pay a million
    const auto replay = t.replay(59);
    REQUIRE(replay.portfolio.shares() == 20);
    REQUIRE(replay.outcomes[1].refusal == sim::Refusal::BuyerCash);
    REQUIRE(replay.portfolio.unrealized(t.price(9)) == 20 * Timeline::kMaxPrice - 2'000);
}

TEST_CASE("money added again and again becomes one entry")
{
    Timeline t{ 42 };
    for (int i = 0; i < 500; ++i) t.add(3, Deposit{ 100'000 });

    auto replay = t.replay(59);
    REQUIRE(replay.outcomes.size() == 1);
    REQUIRE(replay.portfolio.cash() == 50'100'000);

    t.add(3, Deposit{ 100'000, true });   // to the other trader: separate
    REQUIRE(t.replay(59).outcomes.size() == 2);

    const std::vector<Cents> prices(Timeline::kDays, 10'000);
    REQUIRE(t.restore({}, prices, { { 3, Deposit{ 50'000'000 } } }));
}

// A world with one price everywhere, so only the chosen days move.
static Timeline flatWorld()
{
    Timeline t{ 42 };
    t.regenerate(42, sim::Shape::Flat);   // $100 every day
    return t;
}

TEST_CASE("selling short and buying back cheaper makes money")
{
    Timeline t = flatWorld();
    t.paint(30, 8'000, 59, 8'000);
    t.add(10, Sell{ 5 });

    const auto open = t.replay(10);
    REQUIRE(open.portfolio.shares() == -5);
    REQUIRE(open.portfolio.cash() == 150'000);
    REQUIRE(open.portfolio.averageCost() == 10'000);
    REQUIRE(open.other.shares() == 25);
    REQUIRE(t.replay(30).portfolio.unrealized(t.price(30)) == 10'000);

    t.add(30, Buy{ 5 });
    const auto closed = t.replay(59);
    REQUIRE(closed.portfolio.shares() == 0);
    REQUIRE(closed.portfolio.cash() == 110'000);
    REQUIRE(closed.portfolio.realized() == 10'000);
    REQUIRE(closed.portfolio.totalProfit(t.price(59)) == 10'000);
}

TEST_CASE("one trade can pass through zero in either direction")
{
    Timeline t = flatWorld();
    t.add(1, Buy{ 2 });
    t.add(2, Sell{ 5 });   // sells the 2 owned and borrows 3
    REQUIRE(t.replay(2).portfolio.shares() == -3);
    t.add(3, Buy{ 4 });    // returns 3 and owns 1
    REQUIRE(t.replay(3).portfolio.shares() == 1);
    REQUIRE(t.replay(3).portfolio.cash() == 90'000);
    REQUIRE(t.replay(3).portfolio.averageCost() == 10'000);
}

TEST_CASE("a short sale needs half its value as margin")
{
    Timeline t = flatWorld();
    t.add(1, Sell{ 21 });   // $2,100 owed against $1,000 of equity
    REQUIRE(t.replay(1).outcomes[0].refusal == sim::Refusal::Margin);
    REQUIRE(t.replay(1).portfolio.shares() == 0);

    t.add(2, Sell{ 20 });
    REQUIRE(t.replay(2).portfolio.shares() == -20);
}

TEST_CASE("the other trader cannot sell short")
{
    Timeline t = flatWorld();
    t.setSettings({ 1'000'000, 300'000, 2 });
    t.add(1, Buy{ 3 });
    REQUIRE(t.replay(1).outcomes[0].refusal == sim::Refusal::SellerShares);
}

TEST_CASE("a price rise past the margin line forces the shares to be bought back")
{
    Timeline t = flatWorld();
    t.add(1, Sell{ 5 });
    const Cents line = sim::marginCallPrice(t.replay(1).portfolio);
    REQUIRE(line == 23'077);

    t.paint(20, line - 1, 20, line - 1);
    REQUIRE(t.replay(59).calls.empty());

    t.paint(20, line, 20, line);
    const auto after = t.replay(59);   // the price is back to $100, but too late
    REQUIRE(after.calls.size() == 1);
    REQUIRE(after.calls[0].day == 20);
    REQUIRE(after.calls[0].shares == 5);
    REQUIRE(after.calls[0].gain == 50'000 - 5 * line);
    REQUIRE(after.portfolio.shares() == 0);
    REQUIRE(t.replay(19).portfolio.shares() == -5);   // not yet, the day before
}

TEST_CASE("money added in time prevents a margin call")
{
    Timeline t = flatWorld();
    t.add(1, Sell{ 5 });
    t.paint(20, 25'000, 20, 25'000);
    t.add(19, Deposit{ 100'000 });
    REQUIRE(t.replay(59).calls.empty());
}

TEST_CASE("a price jump can leave a debt")
{
    Timeline t = flatWorld();
    t.add(1, Sell{ 20 });
    t.paint(2, 20'000, 2, 20'000);

    const auto replay = t.replay(2);
    REQUIRE(replay.calls[0].cashAfter == -100'000);
    REQUIRE(replay.portfolio.totalProfit(t.price(2)) == -200'000);
}

using sim::CloseOption;
using sim::Exercise;
using sim::OpenOption;
using sim::Refusal;
using sim::CloseFuture;
using sim::OpenFuture;
using sim::Replay;

// A $100 strike, 10 days, buying by default.
static OpenOption callOf(int quantity, bool written = false) { return { true, written, 10'000, 10, quantity }; }
static OpenOption putOf(int quantity, bool written = false) { return { false, written, 10'000, 10, quantity }; }

TEST_CASE("option premiums follow price, strike and time")
{
    REQUIRE(sim::premium(true, 10'000, 10'000, 10, 2) == 252);
    REQUIRE(sim::premium(false, 10'000, 10'000, 10, 2) == 252);   // equal at the strike
    REQUIRE(sim::premium(true, 10'000, 10'000, 20, 2) > 252);     // more time
    REQUIRE(sim::premium(true, 10'000, 10'000, 10, 4) > 252);     // jumpier
    REQUIRE(sim::premium(true, 13'000, 10'000, 0, 2) == 3'000);   // no time left
    REQUIRE(sim::premium(false, 13'000, 10'000, 0, 2) == 0);
    REQUIRE(sim::premium(true, 100, 100'000'000, 5, 1) == 1);     // never free
}

TEST_CASE("a bought call is exercised for you at expiry if it pays")
{
    Timeline t = flatWorld();
    t.add(1, callOf(5));
    REQUIRE(t.replay(1).portfolio.cash() == 100'000 - 5 * 252);

    t.paint(11, 13'000, 11, 13'000);
    const auto onExpiry = t.replay(11);
    REQUIRE(onExpiry.options.size() == 1);       // still yours to use today
    const auto after = t.replay(12);
    REQUIRE(after.options.empty());
    REQUIRE(after.settlements[0].amount == 15'000);
    REQUIRE(after.portfolio.cash() == 100'000 - 1'260 + 15'000);
    REQUIRE(after.portfolio.realized() == 15'000 - 1'260);
}

TEST_CASE("a worthless option just expires")
{
    Timeline t = flatWorld();
    t.add(1, putOf(5));
    const auto after = t.replay(12);
    REQUIRE(after.settlements[0].amount == 0);
    REQUIRE(after.portfolio.realized() == -1'260);
}

TEST_CASE("an option can be exercised early or sold back")
{
    Timeline t = flatWorld();
    const int call = t.add(1, callOf(2));
    const int put = t.add(1, putOf(2));
    t.paint(5, 12'000, 5, 12'000);
    t.add(5, Exercise{ call });
    t.add(5, Exercise{ put });      // worth nothing at $120
    t.add(5, CloseOption{ put });   // but can still be sold for a little

    const auto replay = t.replay(5);
    REQUIRE(replay.outcomes[2].amount == 4'000);
    REQUIRE(replay.outcomes[3].refusal == Refusal::Worthless);
    REQUIRE(replay.outcomes[4].applied);
    REQUIRE(replay.options.empty());
}

TEST_CASE("writing an option earns the premium and owes the payout")
{
    Timeline t = flatWorld();
    t.add(1, callOf(5, true));
    REQUIRE(t.replay(1).portfolio.cash() == 101'260);

    t.paint(11, 11'000, 11, 11'000);
    const auto after = t.replay(12);
    REQUIRE(after.settlements[0].amount == -5'000);
    REQUIRE(after.portfolio.realized() == 1'260 - 5'000);
}

TEST_CASE("written options need margin and can be called")
{
    Timeline t = flatWorld();
    t.add(1, callOf(21, true));
    REQUIRE(t.replay(1).outcomes[0].refusal == Refusal::Margin);
    t.add(2, callOf(10, true));

    const auto open = t.replay(2);
    const sim::MarginLines lines = t.marginLines(open, 2);
    REQUIRE(lines.above > 10'000);
    REQUIRE(lines.below == 0);      // a falling price only helps the writer of a call

    t.paint(3, lines.above, 3, lines.above);
    const auto after = t.replay(3);
    REQUIRE(after.calls.size() == 1);
    REQUIRE(after.calls[0].options == 10);
    REQUIRE(after.options.empty());

    t.paint(3, lines.above - 100, 3, lines.above - 100);
    REQUIRE(t.replay(3).calls.empty());
}

TEST_CASE("a written put is called when the price falls")
{
    Timeline t = flatWorld();
    t.add(1, putOf(20, true));
    REQUIRE(t.marginLines(t.replay(1), 1).below > 0);
    t.paint(2, 3'000, 2, 3'000);
    REQUIRE(t.replay(2).calls.size() == 1);
}

TEST_CASE("options cannot run past the second to last day")
{
    Timeline t = flatWorld();
    t.add(55, callOf(1));
    t.add(58, callOf(1));
    const auto replay = t.replay(58);
    REQUIRE(replay.options[0].terms.expiry == Timeline::kMaxExpiry);
    REQUIRE(replay.outcomes[1].refusal == Refusal::TooLate);
}

TEST_CASE("removing an option removes what was done with it")
{
    Timeline t = flatWorld();
    const int call = t.add(1, callOf(1));
    t.add(2, CloseOption{ call });
    REQUIRE(t.remove(call));
    REQUIRE(t.replay(59).outcomes.empty());
}

TEST_CASE("a restored world links options to their later actions")
{
    Timeline t = flatWorld();
    const std::vector<Cents> prices(Timeline::kDays, 10'000);
    REQUIRE(t.restore({}, prices, { { 1, sim::Buy{ 1 } }, { 1, callOf(2) }, { 3, CloseOption{ 1 } } }));
    const auto replay = t.replay(3);
    REQUIRE(replay.outcomes[2].applied);
    REQUIRE(replay.options.empty());

    REQUIRE_FALSE(t.restore({}, prices, { { 1, sim::Buy{ 1 } }, { 3, CloseOption{ 0 } } }));   // not an option
    REQUIRE_FALSE(t.restore({}, prices, { { 3, CloseOption{ 0 } } }));
}

// --- Futures. flatWorld() is $100 every day, with $1,000 cash. ---

TEST_CASE("a bought future pays each day's price change")
{
    Timeline t = flatWorld();
    t.add(0, OpenFuture{ false, 10, 10 });
    REQUIRE(t.replay(0).portfolio.cash() == 100'000);   // opening costs nothing
    REQUIRE(t.replay(0).setAside == 10'000);            // 10% of $1,000 controlled

    t.paint(1, 10'300, 1, 10'300);
    t.paint(2, 9'500, 2, 9'500);
    REQUIRE(t.replay(1).portfolio.cash() == 103'000);
    REQUIRE(t.replay(1).futuresToday == 3'000);
    REQUIRE(t.replay(2).portfolio.cash() == 95'000);
    REQUIRE(t.replay(2).futuresToday == -8'000);
    REQUIRE(t.replay(2).portfolio.realized() == -5'000);
    REQUIRE(t.replay(2).portfolio.totalProfit(9'500) == -5'000);
}

TEST_CASE("a sold future gains when the price falls, and can be closed")
{
    Timeline t = flatWorld();
    const int id = t.add(0, OpenFuture{ true, 10, 5 });
    t.paint(1, 9'000, 9, 9'000);
    t.add(2, CloseFuture{ id });

    const Replay closed = t.replay(2);
    REQUIRE(closed.portfolio.cash() == 105'000);
    REQUIRE(closed.futures.empty());
    REQUIRE(closed.outcomes.back().amount == 5'000);
    REQUIRE(closed.setAside == 0);
    t.paint(3, 20'000, 9, 20'000);   // no longer matters
    REQUIRE(t.replay(9).portfolio.cash() == 105'000);
}

TEST_CASE("a future ends by itself on its last day")
{
    Timeline t = flatWorld();
    const int id = t.add(0, OpenFuture{ false, 5, 2 });
    t.paint(5, 11'000, 9, 11'000);

    REQUIRE(t.replay(4).futures.size() == 1);
    const Replay ended = t.replay(5);
    REQUIRE(ended.futures.empty());
    REQUIRE(ended.futureEnds.size() == 1);
    REQUIRE(ended.futureEnds[0].future.earned == 2'000);
    REQUIRE(ended.portfolio.cash() == 102'000);

    t.add(6, CloseFuture{ id });
    REQUIRE(t.replay(6).outcomes.back().refusal == Refusal::NotHeld);
}

TEST_CASE("a future needs a tenth of its value in cash")
{
    Timeline t = flatWorld();
    t.add(0, OpenFuture{ false, 10, 99 });   // $990 of deposits: just fits
    REQUIRE(t.replay(0).outcomes.back().applied);
    t.add(0, OpenFuture{ false, 10, 2 });    // $1,010 would not
    REQUIRE(t.replay(0).outcomes.back().refusal == Refusal::Margin);
}

TEST_CASE("the futures deposit cannot be spent")
{
    Timeline t = flatWorld();
    t.add(0, OpenFuture{ false, 10, 20 });   // $200 set aside
    t.add(0, Buy{ 9 });                      // $900 of the $800 free
    REQUIRE(t.replay(0).outcomes.back().refusal == Refusal::Reserved);
    t.add(0, Buy{ 8 });
    REQUIRE(t.replay(0).outcomes.back().applied);
    t.add(0, OpenOption{ true, false, 10'000, 10, 1 });
    REQUIRE(t.replay(0).outcomes.back().refusal == Refusal::Reserved);
}

TEST_CASE("cash under the futures minimum closes every contract")
{
    Timeline t = flatWorld();
    t.add(0, OpenFuture{ false, 20, 50 });   // $5,000 controlled with $1,000
    const Replay start = t.replay(0);
    const Cents line = t.marginLines(start, 0).below;
    REQUIRE(line > 8'000);
    REQUIRE(line < 8'500);
    REQUIRE(t.marginLines(start, 0).above == 0);

    t.paint(1, line + 1, 1, line + 1);
    REQUIRE(t.replay(1).calls.empty());
    t.paint(2, line, 2, line);
    const Replay called = t.replay(2);
    REQUIRE(called.calls.size() == 1);
    REQUIRE(called.calls[0].futures == 50);
    REQUIRE(called.calls[0].cost == 0);        // the losses were paid day by day
    REQUIRE(called.futures.empty());
}

TEST_CASE("a price jump against a future can leave a debt")
{
    Timeline t = flatWorld();
    t.add(0, OpenFuture{ false, 20, 50 });
    t.paint(1, 7'000, 1, 7'000);             // $30 down on 50 contracts
    REQUIRE(t.replay(1).portfolio.cash() == -50'000);
    REQUIRE(t.replay(1).calls.size() == 1);
}

TEST_CASE("futures cannot start on the last day, and are removed with their actions")
{
    Timeline t = flatWorld();
    t.add(Timeline::kDays - 1, OpenFuture{ false, 5, 1 });
    REQUIRE(t.replay(Timeline::kDays - 1).outcomes.back().refusal == Refusal::TooLate);

    const int id = t.add(0, OpenFuture{ false, 5, 1 });
    t.add(1, CloseFuture{ id });
    REQUIRE(t.remove(id));
    REQUIRE(t.replay(Timeline::kDays - 1).outcomes.size() == 1);
}

TEST_CASE("a restored world links futures to their closing")
{
    Timeline t = flatWorld();
    std::vector<Cents> prices(Timeline::kDays, 10'000);
    REQUIRE(t.restore({}, prices, { { 0, OpenFuture{ true, 5, 3 } }, { 2, CloseFuture{ 0 } } }));
    REQUIRE(t.replay(2).futures.empty());
    REQUIRE(t.replay(2).outcomes.back().applied);
    REQUIRE_FALSE(t.restore({}, prices, { { 0, Buy{ 1 } }, { 2, CloseFuture{ 0 } } }));
    REQUIRE_FALSE(t.restore({}, prices, { { 0, OpenFuture{ true, 50, 3 } } }));
}
