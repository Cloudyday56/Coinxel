#pragma once

#include <cstdint>
#include <random>

#include "money.hpp"

namespace sim {

// A seeded random walk. The same seed always gives the same prices.
class PriceModel
{
public:
    static constexpr Cents kStartPrice = 10'000;   // $100.00
    static constexpr Cents kMinPrice = 1'000;      // $10.00
    static constexpr Cents kMaxPrice = 30'000;     // $300.00
    static constexpr std::int64_t kMaxMoveBp = 200;   // 200 basis points = 2%

    explicit PriceModel(std::uint64_t seed);

    void step();                                // advance one tick
    Cents price() const { return price_; }

    // The price rule with the randomness taken out, so it can be tested exactly.
    static Cents applyMove(Cents price, std::int64_t basisPoints);

private:
    std::mt19937_64 rng_;
    Cents price_ = kStartPrice;
};

}  // namespace sim
