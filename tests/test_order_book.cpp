#include <iostream>
#include <string>
#include "order_book.hpp"

Order make_limit(OrderId id, Side side, Price price, Quantity qty) {
    return Order{.id = id, .side = side, .type = OrderType::Limit_Order,
        .price = price, .total_quantity = qty, .filled_quantity = 0,
        .remaining_quantity = qty, .canceled_quantity = 0};
}

int failures = 0;

void check(const std::string& name, bool passed) {
    if (!passed) ++failures;
    std::cout << (passed ? "PASS  " : "FAIL  ") << name << "\n";
}

void check_trade(const std::string& name, const std::optional<Trade>& t,
                 OrderId sell_id, Price price, Quantity qty) {
    check(name, t && t->sell_order_id == sell_id && t->price == price
                  && t->traded_quantity == qty);
}

    void add_sells(OrderBook& book) {   // 12 for sale in total
    book.add_resting(make_limit(1, Side::Sell, 10050, 5));
    book.add_resting(make_limit(2, Side::Sell, 10050, 3));
    book.add_resting(make_limit(3, Side::Sell, 10040, 4));
}

bool adds_up(const Order& o) {      // invariant 23
    return o.total_quantity ==
        o.filled_quantity + o.remaining_quantity + o.canceled_quantity;
}
void add_buys(OrderBook& book) {    // 12 wanted in total
    book.add_resting(make_limit(1, Side::Buy, 10040, 5));
    book.add_resting(make_limit(2, Side::Buy, 10040, 3));
    book.add_resting(make_limit(3, Side::Buy, 10050, 4));
}

void test_sells() {
    {   // E: fully filled, best price first, then earliest
        OrderBook book; add_buys(book);
        Order sell = make_limit(4, Side::Sell, 10040, 10);
        auto t = book.submit_sell(sell);
        check("E: 3 trades", t.size() == 3);
        if (t.size() == 3) {
            check("E: order 3 first, at 10050",
                  t[0].buy_order_id == 3 && t[0].price == 10050);
            check("E: then order 1", t[1].buy_order_id == 1);
            check("E: then order 2", t[2].buy_order_id == 2);
            check("E: seller is order 4", t[0].sell_order_id == 4);
        }
        check("E: 2 still wanted", book.best_bid() && book.front_bid_remaining() == 2);
        check("E: nothing rests", !book.best_ask());
        check("E: adds up", adds_up(sell));
    }
    {   // F: stops at its limit price, leftover rests
        OrderBook book; add_buys(book);
        Order sell = make_limit(4, Side::Sell, 10050, 10);
        check("F: 1 trade", book.submit_sell(sell).size() == 1);
        check("F: rests at 10050", book.best_ask() == 10050);
        check("F: 6 resting", book.best_ask() && book.front_ask_remaining() == 6);
        check("F: best bid 10040", book.best_bid() == 10040);
        check("F: adds up", adds_up(sell));
    }
    {   // G: market order bigger than the book
        OrderBook book; add_buys(book);
        Order sell = make_limit(4, Side::Sell, 0, 20);
        sell.type = OrderType::Market_Order;
        check("G: 3 trades", book.submit_sell(sell).size() == 3);
        check("G: canceled 8", sell.canceled_quantity == 8);
        check("G: nothing rests", !book.best_ask() && !book.best_bid());
        check("G: adds up", adds_up(sell));
    }
}
bool accepted(OrderBook& book, Order o) { return book.submit(o).has_value(); }

void test_submit() {
    OrderBook book;
    check("H: rejects zero quantity", !accepted(book, make_limit(1, Side::Buy, 10050, 0)));
    check("H: rejects negative quantity", !accepted(book, make_limit(1, Side::Buy, 10050, -5)));
    check("H: rejects limit price 0", !accepted(book, make_limit(1, Side::Buy, 0, 5)));
    check("H: book still empty", !book.best_bid() && !book.best_ask());

    check("H: rejected ID can be used", accepted(book, make_limit(1, Side::Sell, 10050, 5)));
    check("H: sell rests", book.best_ask() == 10050);
    check("H: rejects ID in book", !accepted(book, make_limit(1, Side::Sell, 10040, 5)));
    check("H: best ask unchanged", book.best_ask() == 10050);

    Order buy = make_limit(2, Side::Buy, 10050, 5);
    auto t = book.submit(buy);
    check("H: buy trades once", t && t->size() == 1);
    check("H: rejects filled order's ID", !accepted(book, make_limit(1, Side::Sell, 10050, 5)));

    Order market = make_limit(3, Side::Buy, 0, 5);
    market.type = OrderType::Market_Order;
    auto m = book.submit(market);
    check("H: market accepted, no trades", m && m->empty());
    check("H: market canceled", market.canceled_quantity == 5);
}
void test_initial_quantities() {
    OrderBook book;
    accepted(book, make_limit(1, Side::Sell, 10050, 5));
    Order buy = make_limit(2, Side::Buy, 10050, 5);
    buy.remaining_quantity = 0;
    check("K: rejects missing remaining quantity", !book.submit(buy));

    buy = make_limit(3, Side::Buy, 10050, 5);
    buy.filled_quantity = 1;
    check("K: rejects prior fills", !book.submit(buy));

    Order market = make_limit(4, Side::Buy, 0, 5);
    market.type = OrderType::Market_Order;
    market.canceled_quantity = 1;
    check("K: rejects prior cancellations", !book.submit(market));
    check("K: resting sell untouched", book.best_ask() == 10050 &&
          book.front_ask_remaining() == 5);

    buy = make_limit(2, Side::Buy, 10050, 5);
    auto trades = book.submit(buy);
    check("K: corrected order can reuse rejected ID and trade",
          trades && trades->size() == 1 && trades->front().traded_quantity == 5);
}

void test_cancel() {
    {   // I: cancel from the middle keeps the others in order
        OrderBook book;
        for (OrderId id : {1, 2, 3}) accepted(book, make_limit(id, Side::Sell, 10050, 5));
        check("I: cancels order 2", book.cancel(2).has_value());
        check("I: second cancel rejected", !book.cancel(2));
        check("I: unknown ID rejected", !book.cancel(99));
        check("I: canceled ID not reusable", !accepted(book, make_limit(2, Side::Sell, 10050, 5)));
        Order buy = make_limit(4, Side::Buy, 10050, 10);
        auto t = book.submit(buy);
        check("I: trades with 1 then 3", t && t->size() == 2
              && (*t)[0].sell_order_id == 1 && (*t)[1].sell_order_id == 3);
        check("I: filled order can't be canceled", !book.cancel(1));
    }
    {   // J: partly filled, then canceled
        OrderBook book;
        accepted(book, make_limit(1, Side::Buy, 10040, 10));
        accepted(book, make_limit(2, Side::Sell, 10040, 4));
        auto c = book.cancel(1);
        check("J: filled 4, canceled 6", c && c->filled_quantity == 4
              && c->canceled_quantity == 6 && c->remaining_quantity == 0);
        check("J: adds up", c && adds_up(*c));
        check("J: price level gone", !book.best_bid());
    }
}
void test_replace() {
    {   // K: reducing keeps its place
        OrderBook book;
        accepted(book, make_limit(1, Side::Sell, 10050, 5));
        accepted(book, make_limit(2, Side::Sell, 10050, 5));
        check("K: reduce accepted", book.replace(1, 10, 10050, 2).has_value());
        check("K: order 1 still first, 2 left", book.front_ask_remaining() == 2);
        auto c = book.cancel(1);
        check("K: canceled 3 + 2", c && c->canceled_quantity == 5 && adds_up(*c));
    }
    {   // L: increasing loses its place
        OrderBook book;
        accepted(book, make_limit(1, Side::Sell, 10050, 5));
        accepted(book, make_limit(2, Side::Sell, 10050, 4));
        check("L: increase accepted", book.replace(1, 10, 10050, 8).has_value());
        check("L: order 2 is first now", book.front_ask_remaining() == 4);
        check("L: old ID gone, new ID there", !book.cancel(1) && book.cancel(10));
    }
    {   // M: new price trades immediately
        OrderBook book;
        accepted(book, make_limit(1, Side::Buy, 10040, 5));
        accepted(book, make_limit(2, Side::Sell, 10050, 5));
        auto t = book.replace(2, 10, 10040, 5);
        check("M: trades with order 1", t && t->size() == 1 && (*t)[0].buy_order_id == 1);
        check("M: book empty", !book.best_bid() && !book.best_ask());
    }
    {   // N: a rejected replace changes nothing
        OrderBook book;
        accepted(book, make_limit(1, Side::Sell, 10050, 5));
        accepted(book, make_limit(2, Side::Sell, 10060, 5));
        check("N: unknown ID", !book.replace(99, 10, 10050, 5));
        check("N: zero quantity", !book.replace(1, 10, 10050, 0));
        check("N: bad price", !book.replace(1, 10, 0, 5));
        check("N: new ID already used", !book.replace(1, 2, 10050, 9));
        check("N: order 1 untouched", book.best_ask() == 10050 && book.front_ask_remaining() == 5);
    }
}
int main() {   // A: fully filled
    {
        OrderBook book; add_sells(book);
        Order buy = make_limit(4, Side::Buy, 10050, 10);
        check("A: 3 trades", book.submit_buy(buy).size() == 3);
        check("A: 2 left for sale", book.front_ask_remaining() == 2);
        check("A: nothing rests", !book.best_bid());
        check("A: adds up", adds_up(buy));
}
    {   // B: buys everything, leftover rests
        OrderBook book; add_sells(book);
        Order buy = make_limit(4, Side::Buy, 10050, 15);
        check("B: 3 trades", book.submit_buy(buy).size() == 3);
        check("B: no sells left", !book.best_ask());
        check("B: rests at 10050", book.best_bid() == 10050);
        check("B: 3 resting", book.best_bid() && book.front_bid_remaining() == 3);
        check("B: adds up", adds_up(buy));
    }
    {   // C: stops at its limit price
        OrderBook book; add_sells(book);
        Order buy = make_limit(4, Side::Buy, 10040, 10);
        check("C: 1 trade", book.submit_buy(buy).size() == 1);
        check("C: rests at 10040", book.best_bid() == 10040);
        check("C: best ask 10050", book.best_ask() == 10050);
        check("C: adds up", adds_up(buy));
    }
    {   // D: market order bigger than the book
        OrderBook book; add_sells(book);
        Order buy = make_limit(4, Side::Buy, 0, 20);
        buy.type = OrderType::Market_Order;
        check("D: 3 trades", book.submit_buy(buy).size() == 3);
        check("D: filled 12", buy.filled_quantity == 12);
        check("D: canceled 8", buy.canceled_quantity == 8);
        check("D: nothing rests", !book.best_bid());
        check("D: adds up", adds_up(buy));
    }
    test_sells();
    test_submit();
    test_cancel();
    test_initial_quantities();
    test_replace();

    std::cout << "\n" << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
