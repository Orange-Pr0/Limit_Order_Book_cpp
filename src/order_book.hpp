#pragma once
#include <list>
#include <map>
#include <vector>
#include <unordered_set>
#include <optional>
#include <algorithm>
#include <unordered_map>
#include "order.hpp"
#include "trade.hpp"

class OrderBook {
public:
    void add_resting(const Order& order);
    std::optional<Price> best_ask() const;
    std::optional<Price> best_bid() const;
    Quantity front_ask_remaining() const;
    Quantity front_bid_remaining() const;
    std::optional<Trade> match_buy_once(Order& incoming);
    std::vector<Trade> submit_buy(Order& incoming);
    std::optional<Trade> match_sell_once(Order& incoming);
    std::vector<Trade> submit_sell(Order& incoming);
    std::optional<std::vector<Trade>> submit(Order& order);
    std::optional<Order> cancel(OrderId id);
    std::optional<std::vector<Trade>> replace(OrderId id, OrderId new_id,
                                          Price price, Quantity quantity);

private:
    std::map<Price, std::list<Order>, std::greater<Price>> bid;
    std::map<Price, std::list<Order>> ask;
    std::unordered_set<OrderId> seen_id;
    struct Location {
        Side side;
        Price price;
        std::list<Order>::iterator it;
    };
    std::unordered_map<OrderId, Location> index;
    
};