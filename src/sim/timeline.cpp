#include "timeline.hpp"

#include <algorithm>
#include <cstdlib>

#include "price_model.hpp"

namespace sim {

Timeline::Timeline(std::uint64_t seed)
{
    regenerate(seed);
}

void Timeline::regenerate(std::uint64_t seed)
{
    PriceModel model{ seed };
    prices_.clear();
    for (int day = 0; day < kDays; ++day)
    {
        prices_.push_back(model.price());
        for (int i = 0; i < 3; ++i) model.step();   // a day moves more than one tick
    }
}

void Timeline::nudge(int day, Cents delta, int radius)
{
    const int first = std::max(0, day - radius);
    const int last = std::min(kDays - 1, day + radius);
    for (int i = first; i <= last; ++i)
    {
        // Full change on the chosen day, fading out towards the edges.
        const Cents change = delta * (radius + 1 - std::abs(i - day)) / (radius + 1);
        Cents& value = prices_[static_cast<std::size_t>(i)];
        value = std::clamp(value + change, PriceModel::kMinPrice, PriceModel::kMaxPrice);
    }
}

int Timeline::add(int day, Action action)
{
    events_.push_back({ std::clamp(day, 0, kDays - 1), action, nextId_ });
    return nextId_++;
}

bool Timeline::remove(int id)
{
    return std::erase_if(events_, [id](const Event& e) { return e.id == id; }) > 0;
}

bool Timeline::undo()
{
    if (events_.empty()) return false;
    events_.pop_back();
    return true;
}

Replay Timeline::replay(int day) const
{
    // Sort a copy by date. 'stable' keeps same-day events in the order they were added.
    std::vector<Event> ordered = events_;
    std::ranges::stable_sort(ordered, {}, &Event::day);

    Replay result;
    Portfolio& portfolio = result.portfolio;
    for (const Event& event : ordered)
    {
        if (event.day > day) break;

        const Cents today = price(event.day);
        const Cents realizedBefore = portfolio.realized();
        bool applied = true;
        if (const Buy* buy = std::get_if<Buy>(&event.action))
        {
            applied = portfolio.cash() >= today * buy->quantity;
            for (int i = 0; applied && i < buy->quantity; ++i)
            {
                applied = portfolio.buy(today) == TradeResult::Ok;
            }
        }
        else if (const Sell* sell = std::get_if<Sell>(&event.action))
        {
            applied = portfolio.shares() >= sell->quantity;
            for (int i = 0; applied && i < sell->quantity; ++i)
            {
                applied = portfolio.sell(today) == TradeResult::Ok;
            }
        }
        else
        {
            portfolio.deposit(std::get<Deposit>(event.action).amount);
        }
        result.outcomes.push_back({ event, applied, today, portfolio.realized() - realizedBefore,
                                    portfolio.cash(), portfolio.shares() });
    }
    return result;
}

}  // namespace sim
