#pragma once

#include "money.hpp"

namespace sim {

// One option covers one share (real contracts usually cover 100).
// A call is the right to buy at the strike price, a put the right to sell.
struct OptionTerms
{
    bool call;
    Cents strike;
    int expiry;   // the last day it can be used
};

// What using it right now would pay: never negative.
Cents intrinsicValue(bool call, Cents strike, Cents price);

// A fair price for one option, from the Black-Scholes formula with no interest.
// jumpiness is how much the share price tends to move in one day, in percent.
// With no days left it is worth exactly its intrinsic value.
Cents premium(bool call, Cents price, Cents strike, int daysLeft, int jumpiness);

}  // namespace sim
