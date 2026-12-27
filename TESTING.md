# Manual tests

Run `npm run dev` in `web/`, then work through any suite. Each one starts fresh.

**Fresh start** means: press **Reset**, then **World → Flat** (the price is $100 every day), then close the panel.
You start with $1,000. Sam starts with $3,000 and 20 shares.

**Changing a price exactly:** the **↑ / ↓** keys move the current day's price by $2, and **→ / ←** change the day.
If the keys do nothing, click the 3D world first (the Shares box swallows them).

## 1. Buying and selling

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 5, **Buy** | Your cash $500, 5 shares. Sam $3,500, 15 shares |
| 2 | **→** 10 times, then **↓** 10 times | Price $80. Your unrealized −$100 |
| 3 | **↑** 20 times | Price $120. Unrealized +$100 |
| 4 | **Sell** | Cash $1,100, 0 shares, realized +$100 |
| 5 | **Undo** | The sale is gone: 5 shares again |
| 6 | **←** 10 times | Day 1: price $100, unrealized $0 |

## 2. Trades that are not allowed

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 11 | **Buy** is grey (it needs $1,100) |
| 2 | Shares 10 | **Buy** works |
| 3 | World → Your cash 5000, then Shares 21 | **Buy** grey: "Sam only has 20 to sell" |
| 4 | Shares 31 | **Sell short** grey too: Sam cannot pay $3,100 |

## 3. Short selling for a profit

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 5, **Sell short** | Cash $1,500, "owes 5", margin call at $230.77, five red frames, Sam 25 shares |
| 2 | **→** 10 times, then **↓** 10 times | Buying back now costs $400. Unrealized +$100 |
| 3 | **Buy to cover** | Cash $1,100, 0 shares, realized +$100, red frames gone |

## 4. How much you can short

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 21 | **Sell short** grey: "Your cash only backs selling 20" |
| 2 | Shares 20 | **Sell short** works |

## 5. Margin call

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 5, **Sell short** | Dashed line at $230.77 |
| 2 | **Draw**: on a later day, drag above the dashed line | A red ✕ appears on that day, and a margin call in Trades |
| 3 | **Play** | On that day: red flash, red frames and coins fly to the lender, 0 shares owed |
| 4 | Click below the chart on an earlier day | You still owe 5 (it has not happened yet) |
| 5 | Tick **Hide future** | The ✕ is hidden until you reach that day |

## 6. Rescuing a short

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 5, **Sell short**, **Add $1,000** | The margin line moves up to $384.62 |
| 2 | **Draw** a later day to about $300 | No margin call |
| 3 | Press **×** on "Added $1,000" | The margin call appears |

## 7. Ending in debt

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. Shares 20, **Sell short** | Margin line at $115.39 |
| 2 | **Draw** a later day to well above $150, then **Play** | Cash is negative, a "debt" tag appears, **Buy** is grey |

## 8. Views, themes, sharing

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start, **Sell short** 5, then **Sam** view | Buttons read "Sam buys / Sam sells" |
| 2 | In Sam view, look at "Sam buys" | Grey: you have no shares, and Sam cannot borrow them for you |
| 3 | **Dark**, then reload the page | Dark is remembered |
| 4 | World → **Copy link**, **Reset**, paste the link in the address bar | The same trades and prices come back |

## Options: how they work here

- One option covers 1 share. A **call** pays you when the price is above its strike, a **put** when below.
- The premium depends on today's price, the strike, the days left and the price jumpiness. It never looks ahead.
- **Exercise** any day up to expiry, or **Sell** it back. If you leave a profitable one, it pays out by itself the day after.
- Switching to **Sell** writes an option: you get the premium and owe the payout. It needs margin, like a short.

In these suites, change the price only **5 or more days** after you bought, so the drag does not also move day 1.

## 9. Buying a call

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Options**, How many 5 | "Premium $2.52 each · you pay $12.60 · expires Jan 18" |
| 2 | **Buy 5 calls** | Cash $987.40, five green slips by the desk, "5 × $100 call" under Your options |
| 3 | Close the panel. **→** 5 times, **↑** 15 times | Price $130, **Exercise $150.00** lights up |
| 4 | Press it | Coins fly to you. Cash $1,137.40, realized +$137.40 |

## 10. Expiry

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Options**: buy 5 calls, then **Put** and buy 5 puts | Cash $974.80 |
| 2 | Close the panel. **→** 10 times, **↑** 15 times | "last day today": the call is worth $150, the put $0 |
| 3 | **Day ›** | The call pays out $150 by itself, the put expires worthless. Cash $1,124.80 |

## 11. Selling options

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Options**: **Call**, **Sell**, How many 21 | Grey: "Not enough cash behind you to sell that many" |
| 2 | How many 10, **Sell 10 calls** | Cash $1,025.20, framed slips, margin call at $155.79 |
| 3 | **Draw** a day before Jan 18 to well above the dashed line, then **Play** | Margin call: the options are bought back at a loss |

## 12. What changes the premium

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Options** | $2.52 for a 10-day call at $100 |
| 2 | Expires in 20 days | $3.57: more time costs more |
| 3 | Back to 10 days. **World**: price jumpiness 4, then **Options** | $5.04: a jumpier share costs more |

## Futures: how they work here

- One future covers 1 share. **Buy** gains when the price rises, **Sell** when it falls. Opening costs nothing.
- Each day, the change in price is added to or taken from your cash.
- 10% of the value you control is **set aside**: still your cash, but you cannot spend it.
- If your cash falls below 5% of that value, every future is closed (a margin call).
- **Close** any day, or it ends by itself on its last day. There is nothing to exercise.

## 13. Buying a future

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Futures**, How many 10 | "Controls $1,000.00 · sets aside $100.00 · ends Jan 18" |
| 2 | **Buy 10 futures** | Cash stays $1,000, set aside $100, coins stacked at the futures stall |
| 3 | Close the panel. **→** 5 times, **↑** 5 times | Price $110. Cash $1,100, futures today +$20, set aside $110 |
| 4 | **Day ›** | Price $108. Cash $1,080, futures today −$20 |
| 5 | **Close** under Your futures | Cash stays $1,080, "+$80.00 in all" in Trades, the stacks at the futures stall are gone |

## 14. Selling a future, and the last day

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Futures**: **Sell**, How many 10, Ends in 5 days, **Sell 10 futures** | Margin call at $190.48 |
| 2 | Close the panel. **→** 5 times, **↓** 5 times | Price $90. Cash $1,100, and the future is gone by itself: "ended +$100.00" |

## 15. The deposit cannot be spent

| # | Do | Expect |
|---|----|--------|
| 1 | Fresh start. **Futures**: **Buy**, How many 99, **Buy 99 futures** | Set aside $990, margin call under $94.63 |
| 2 | How many 2 | Grey: "Not enough cash to set aside for that many" |
| 3 | Close the panel | **Buy** 1 share is grey: "$990.00 of your cash is set aside for futures" |

## 16. A futures margin call

Continue from suite 15.

| # | Do | Expect |
|---|----|--------|
| 1 | **→** 5 times, **↓** 4 times | Cash $366.40, "Jan 8 · margin call: 99 futures closed" |
| 2 | **←** 5 times, then **Play** | Coins leave your pile each day. On Jan 8: red flash |
| 3 | **Reset**, **World → Flat**, buy 99 futures again. **Draw**: click a later day far below $90 | Cash goes negative: a debt, from a deposit of $990 |

## 17. Clicking the stalls

| # | Do | Expect |
|---|----|--------|
| 1 | Hover over the options stall, then the futures stall | The cursor turns into a hand |
| 2 | Click the options stall, then the futures stall | Each opens its panel; the other one closes |
| 3 | Click the same stall again | Its panel closes |
| 4 | Drag the world, starting on a stall | The world turns and no panel opens |
| 5 | **Sam** view, click a stall | Nothing opens |
