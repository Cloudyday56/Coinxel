#include "options.hpp"

#include <algorithm>
#include <cmath>

namespace sim {
namespace {

// The chance that a standard normal ("bell curve") number is below x.
double below(double x)
{
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

}  // namespace

Cents intrinsicValue(bool call, Cents strike, Cents price)
{
    return std::max<Cents>(0, call ? price - strike : strike - price);
}

Cents premium(bool call, Cents price, Cents strike, int daysLeft, int jumpiness)
{
    const Cents now = intrinsicValue(call, strike, price);
    if (daysLeft <= 0) return now;

    // How far the price is likely to wander before expiry, as a fraction.
    const double spread = (jumpiness / 100.0) * std::sqrt(static_cast<double>(daysLeft));
    const double s = static_cast<double>(price);
    const double k = static_cast<double>(strike);
    const double d1 = std::log(s / k) / spread + spread / 2.0;
    const double d2 = d1 - spread;
    const double value = call ? s * below(d1) - k * below(d2) : k * below(-d2) - s * below(-d1);

    // A chance of paying off is never free.
    return std::max({ static_cast<Cents>(std::llround(value)), now, Cents{ 1 } });
}

}  // namespace sim
