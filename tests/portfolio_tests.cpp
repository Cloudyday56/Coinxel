#include <catch2/catch_test_macros.hpp>

#include "portfolio.hpp"
#include "price_model.hpp"

using sim::Portfolio;
using sim::TradeResult;

TEST_CASE("a new portfolio has $1,000 and no profit")
{
    const Portfolio p;
    REQUIRE(p.cash() == 100'000);
    REQUIRE(p.shares() == 0);
    REQUIRE(p.averageCost() == 0);
    REQUIRE(p.totalProfit(10'000) == 0);
}

TEST_CASE("cannot buy without enough cash")
{
    Portfolio p;
    REQUIRE(p.buy(100'001) == TradeResult::NotEnoughCash);
    REQUIRE(p.cash() == 100'000);
    REQUIRE(p.shares() == 0);
}

TEST_CASE("can spend exactly all the cash")
{
    Portfolio p;
    REQUIRE(p.buy(100'000) == TradeResult::Ok);
    REQUIRE(p.cash() == 0);
}

TEST_CASE("cannot sell shares you do not own")
{
    Portfolio p;
    REQUIRE(p.sell(10'000) == TradeResult::NoShares);
    REQUIRE(p.cash() == 100'000);
    REQUIRE(p.realized() == 0);
}

TEST_CASE("the worked example from the plan")
{
    Portfolio p;
    REQUIRE(p.buy(10'000) == TradeResult::Ok);
    REQUIRE(p.buy(10'400) == TradeResult::Ok);
    REQUIRE(p.averageCost() == 10'200);

    REQUIRE(p.sell(11'000) == TradeResult::Ok);
    REQUIRE(p.cash() == 90'600);
    REQUIRE(p.costBasis() == 10'200);
    REQUIRE(p.realized() == 800);
    REQUIRE(p.unrealized(11'000) == 800);
    REQUIRE(p.totalProfit(11'000) == 1'600);

    p.deposit(100'000);
    REQUIRE(p.cash() == 190'600);
    REQUIRE(p.deposited() == 200'000);
    REQUIRE(p.totalProfit(11'000) == 1'600);   // added money is not profit

    REQUIRE(p.unrealized(9'500) == -700);
    REQUIRE(p.totalProfit(9'500) == 100);
}

TEST_CASE("rounding the average cost never loses a cent")
{
    Portfolio p;
    REQUIRE(p.buy(10'000) == TradeResult::Ok);
    REQUIRE(p.buy(10'000) == TradeResult::Ok);
    REQUIRE(p.buy(10'001) == TradeResult::Ok);

    REQUIRE(p.sell(10'000) == TradeResult::Ok);
    REQUIRE(p.costBasis() == 20'001);
    REQUIRE(p.sell(10'000) == TradeResult::Ok);
    REQUIRE(p.costBasis() == 10'000);
    REQUIRE(p.sell(10'000) == TradeResult::Ok);
    REQUIRE(p.costBasis() == 0);
    REQUIRE(p.realized() == -1);
}

TEST_CASE("total profit always equals realized plus unrealized")
{
    sim::PriceModel prices{ 3 };
    Portfolio p;
    for (int i = 0; i < 5'000; ++i)
    {
        prices.step();
        // A fixed mix of actions. Some are rejected, which is fine here.
        if (i % 3 == 0) static_cast<void>(p.buy(prices.price()));
        if (i % 7 == 0) static_cast<void>(p.sell(prices.price()));
        if (i % 500 == 0) p.deposit(100'000);

        REQUIRE(p.totalProfit(prices.price()) == p.realized() + p.unrealized(prices.price()));
    }
}
