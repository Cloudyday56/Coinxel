#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "money.hpp"
#include "price_model.hpp"

using sim::Cents;
using sim::PriceModel;

static std::vector<Cents> firstPrices(PriceModel model, const int count)
{
    std::vector<Cents> prices;
    for (int i = 0; i < count; ++i)
    {
        model.step();
        prices.push_back(model.price());
    }
    return prices;
}

TEST_CASE("price starts at $100")
{
    REQUIRE(PriceModel{ 42 }.price() == 10'000);
}

TEST_CASE("same seed gives the same prices")
{
    REQUIRE(firstPrices(PriceModel{ 42 }, 500) == firstPrices(PriceModel{ 42 }, 500));
}

TEST_CASE("different seeds give different prices")
{
    REQUIRE(firstPrices(PriceModel{ 1 }, 50) != firstPrices(PriceModel{ 2 }, 50));
}

TEST_CASE("a move is a percentage in basis points, with the fraction dropped")
{
    REQUIRE(PriceModel::applyMove(10'000, 150) == 10'150);
    REQUIRE(PriceModel::applyMove(10'001, -150) == 9'851);   // change is -150.015 cents
}

TEST_CASE("price stays within its limits")
{
    REQUIRE(PriceModel::applyMove(PriceModel::kMinPrice, -200) == PriceModel::kMinPrice);
    REQUIRE(PriceModel::applyMove(PriceModel::kMaxPrice, 200) == PriceModel::kMaxPrice);
}

TEST_CASE("one tick never moves the price by more than 2%")
{
    PriceModel model{ 7 };
    for (int i = 0; i < 10'000; ++i)
    {
        const Cents before = model.price();
        model.step();
        const Cents change = model.price() - before;
        REQUIRE(change * 50 <= before);
        REQUIRE(change * 50 >= -before);
    }
}

TEST_CASE("money is formatted from cents")
{
    REQUIRE(sim::formatDollars(10'150) == "$101.50");
    REQUIRE(sim::formatDollars(-5) == "-$0.05");
}
