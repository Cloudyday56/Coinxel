#pragma once

#include <cstdint>
#include <format>
#include <string>

namespace sim {

// All money is a whole number of cents. 64 bits, like Java's long.
using Cents = std::int64_t;

// 10150 -> "$101.50", -5 -> "-$0.05"
inline std::string formatDollars(Cents amount)
{
    const char* sign = amount < 0 ? "-" : "";
    const Cents absolute = amount < 0 ? -amount : amount;
    return std::format("{}${}.{:02}", sign, absolute / 100, absolute % 100);
}

}  // namespace sim
