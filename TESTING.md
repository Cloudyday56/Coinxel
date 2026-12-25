# Manual tests (web app)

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
