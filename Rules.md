# Order Book Rules

Rules for a single-instrument limit order book simulator.

## Orders

1. Every order has a unique ID, a side (buy or sell), a type (limit or market) and a quantity. Limit orders also have a price.
2. Prices are integers in ticks: 1 tick = $0.01, so $100.25 is `10025`.
3. Quantities are whole numbers greater than 0.
4. An order is rejected if its quantity is zero or negative; if it is a limit order with a zero or negative price; or if its ID has been used by an earlier accepted order. A market order stores price 0. Order Id cannot be reused.

## Priority

5. Better price goes first: highest for buys, lowest for sells.
6. At the same price, the earlier order goes first.

## Matching

7. Orders are processed one at a time, each finishing before the next starts.
8. A limit buy trades if its price >= the best ask. A limit sell trades if its price <= the best bid.
9. A market order trades at any available price.
10. Trades happen at the resting order's price.
11. Trade quantity is the smaller of the two remaining quantities.
12. Matching continues until the incoming order is filled or nothing more can match.

## Leftovers

13. An unfilled limit remainder rests in the book at its limit price, at the back of that price's queue.
14. An unfilled market remainder is canceled.
15. A partly filled resting order keeps its place in the queue.
16. A fully filled order is removed from the book.

## Cancel and replace

17. Canceling removes whatever remains of an order. Past trades stand.
18. Canceling or replacing an order that is not in the book is rejected.
19. Reducing the quantity at the same price keeps the order's place. The amount removed counts as canceled.
20. Changing the price or increasing the quantity cancels the order and submits a new one with a new ID. The new order loses the old place in the queue and may trade immediately.

## Invariants

These hold after every order is fully processed.

21. Best bid < best ask, if both exist.
22. Every resting order has remaining quantity > 0.
23. For every accepted order: original = filled + remaining + canceled.
24. Total quantity bought = total quantity sold.
25. The same input always gives the same output.
