#pragma once

#include <cstdint>

#include "money.hpp"

namespace sim {

enum class TradeResult { Ok, NotEnoughCash, NoShares };

// Cash, shares and profit/loss for one stock, using average cost.
class Portfolio
{
public:
    static constexpr Cents kStartingCash = 100'000;   // $1,000.00

    Portfolio() = default;
    // A trader who already owns shares, bought at costPerShare.
    Portfolio(Cents cash, std::int64_t shares, Cents costPerShare)
        : cash_(cash), deposited_(cash + shares * costPerShare),
          costBasis_(shares * costPerShare), shares_(shares) {}

    // Trades are one share at a time. A rejected trade changes nothing.
    [[nodiscard]] TradeResult buy(Cents price);
    [[nodiscard]] TradeResult sell(Cents price);
    void deposit(Cents amount);

    bool canBuy(Cents price) const { return cash_ >= price; }
    bool canSell() const { return shares_ > 0; }

    Cents cash() const { return cash_; }
    std::int64_t shares() const { return shares_; }
    Cents costBasis() const { return costBasis_; }   // paid for the shares still held
    Cents deposited() const { return deposited_; }   // starting cash plus money added
    Cents realized() const { return realized_; }

    Cents averageCost() const;                       // 0 when no shares are held
    Cents unrealized(Cents price) const;
    Cents totalProfit(Cents price) const;            // always realized + unrealized

private:
    Cents cash_ = kStartingCash;
    Cents deposited_ = kStartingCash;
    Cents costBasis_ = 0;
    Cents realized_ = 0;
    std::int64_t shares_ = 0;
};

}  // namespace sim
