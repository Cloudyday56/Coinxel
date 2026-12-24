#pragma once

#include <chrono>
#include <format>
#include <string>

namespace sim {

// A fictional calendar of trading days: weekdays only, starting Monday 4 January 2027.
// Index 0 -> "Mon, Jan 4".
inline std::string tradingDate(int index)
{
    using namespace std::chrono;
    constexpr sys_days first{ year{ 2027 } / January / 4 };
    const sys_days date = first + days{ index / 5 * 7 + index % 5 };   // skip weekends

    const year_month_day ymd{ date };
    const char* weekdays[] = { "Mon", "Tue", "Wed", "Thu", "Fri" };
    const char* months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                             "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    return std::format("{}, {} {}", weekdays[index % 5],
                       months[static_cast<unsigned>(ymd.month()) - 1],
                       static_cast<unsigned>(ymd.day()));
}

}  // namespace sim
