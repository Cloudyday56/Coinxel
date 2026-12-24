#include "portfolio.hpp"

namespace sim {
namespace {

// total / count, rounded to the nearest cent (halves go up). Both are non-negative.
Cents roundedShare(Cents total, std::int64_t count)
{
    return (total + count / 2) / count;
}

}  // namespace

TradeResult Portfolio::buy(Cents price)
{
    if (!canBuy(price))
    {
        return TradeResult::NotEnoughCash;
    }
    cash_ -= price;
    costBasis_ += price;
    ++shares_;
    return TradeResult::Ok;
}

TradeResult Portfolio::sell(Cents price)
{
    if (!canSell())
    {
        return TradeResult::NoShares;
    }
    // Selling the last share removes the whole remaining basis, so no cent is lost.
    const Cents removed = roundedShare(costBasis_, shares_);
    cash_ += price;
    costBasis_ -= removed;
    realized_ += price - removed;
    --shares_;
    return TradeResult::Ok;
}

void Portfolio::deposit(Cents amount)
{
    cash_ += amount;
    deposited_ += amount;   // counted as money put in, so it is never profit
}

Cents Portfolio::averageCost() const
{
    return shares_ == 0 ? 0 : roundedShare(costBasis_, shares_);
}

Cents Portfolio::unrealized(Cents price) const
{
    return shares_ * price - costBasis_;
}

Cents Portfolio::totalProfit(Cents price) const
{
    return cash_ + shares_ * price - deposited_;
}

}  // namespace sim
