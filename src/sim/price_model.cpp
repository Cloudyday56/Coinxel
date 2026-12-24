#include "price_model.hpp"

#include <algorithm>

namespace sim {

PriceModel::PriceModel(std::uint64_t seed) : rng_(seed) {}

void PriceModel::step()
{
    // Map the raw random number to -200..+200 ourselves: the engine's output is
    // fixed by the C++ standard, but std::uniform_int_distribution's is not.
    constexpr std::uint64_t choices = 2 * kMaxMoveBp + 1;
    const auto basisPoints = static_cast<std::int64_t>(rng_() % choices) - kMaxMoveBp;
    price_ = applyMove(price_, basisPoints);
}

Cents PriceModel::applyMove(Cents price, std::int64_t basisPoints)
{
    const Cents change = price * basisPoints / 10'000;   // drops the fraction
    return std::clamp(price + change, kMinPrice, kMaxPrice);
}

}  // namespace sim
