#include "portfolio.hpp"

namespace sim {
namespace {

// total / count, rounded to the nearest cent (halves go up). Both must have the same sign.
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
    if (shares_ < 0)
    {
        forceCover(price);   // buying while short returns a borrowed share
        return TradeResult::Ok;
    }
    cash_ -= price;
    costBasis_ += price;
    ++shares_;
    return TradeResult::Ok;
}

void Portfolio::sellShort(Cents price)
{
    cash_ += price;
    costBasis_ -= price;
    --shares_;
}

void Portfolio::forceCover(Cents price)
{
    if (shares_ >= 0) return;
    // What one of the borrowed shares was sold for.
    const Cents received = roundedShare(-costBasis_, -shares_);
    cash_ -= price;
    costBasis_ += received;
    realized_ += received - price;
    ++shares_;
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

void Portfolio::settle(Cents cashChange, Cents gain)
{
    cash_ += cashChange;
    realized_ += gain;
}

Cents Portfolio::averageCost() const
{
    if (shares_ == 0) return 0;
    return shares_ > 0 ? roundedShare(costBasis_, shares_) : roundedShare(-costBasis_, -shares_);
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
