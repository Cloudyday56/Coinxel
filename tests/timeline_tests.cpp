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
    t.add(20, Sell{});
    REQUIRE_FALSE(t.replay(59).outcomes.front().applied);   // nothing to sell yet

    t.add(10, Buy{});
    const auto replay = t.replay(59);
    REQUIRE(replay.outcomes.size() == 2);
    REQUIRE(replay.outcomes[1].applied);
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
    t.add(20, Sell{ 4 });   // only 3 are owned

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
