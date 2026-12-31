#include "order_book.hpp"

void OrderBook::add_resting(const Order& order) {
    if(order.side == Side::Buy) {
        bid[order.price].push_back(order);
        auto& queue = bid[order.price];
        index[order.id] = Location{order.side, order.price, std::prev(queue.end())};
    } else {
        ask[order.price].push_back(order);
        auto& queue = ask[order.price];
        index[order.id] = Location{order.side, order.price, std::prev(queue.end())};
    }
    
}

std::optional<Price> OrderBook::best_ask() const {
    if(ask.empty()) return std::nullopt;
    return ask.begin()->first;
}

std::optional<Price> OrderBook::best_bid() const {
    if(bid.empty()) return std::nullopt;
    return bid.begin()->first;
}

Quantity OrderBook::front_ask_remaining() const {
    return ask.begin()->second.front().remaining_quantity;
}

Quantity OrderBook::front_bid_remaining() const {
    return bid.begin()->second.front().remaining_quantity;
}
std::optional<Trade> OrderBook::match_buy_once(Order& incoming) {
    if(ask.empty()) return std::nullopt;
    
    auto level = ask.begin();
    auto& sell_order = level->second.front();
    if(incoming.type == OrderType::Limit_Order  && 
    best_ask() > incoming.price) {
        return std::nullopt;
    }
    if(incoming.remaining_quantity == 0)    return std::nullopt;

    Quantity qty = std::min(sell_order.remaining_quantity, incoming.remaining_quantity);
    Trade trade{.sell_type = sell_order.type, .sell_order_id = sell_order.id, .buy_type = incoming.type, .buy_order_id = incoming.id, 
    .price = sell_order.price, .traded_quantity=qty};
    sell_order.filled_quantity+=qty;
    incoming.filled_quantity+=qty;

    sell_order.remaining_quantity-=qty;
    incoming.remaining_quantity-=qty;
    if(sell_order.remaining_quantity == 0) {
        index.erase(sell_order.id);
        level->second.pop_front();
    }
    if(level->second.empty())  ask.erase(level); 
    return trade;
}

std::vector<Trade> OrderBook::submit_buy(Order& incoming) {
    std::vector<Trade> trades;
    while(auto trade = match_buy_once(incoming))
        trades.push_back(*trade);
    if(incoming.remaining_quantity > 0) {
        if(incoming.type == OrderType::Market_Order) {
            incoming.canceled_quantity += incoming.remaining_quantity;
            incoming.remaining_quantity = 0;
        } else {
            add_resting(incoming);
        }
    }
    return trades;
}

std::optional<Trade> OrderBook::match_sell_once(Order& incoming) {
    if(bid.empty()) return std::nullopt;
    
    auto level = bid.begin();
    auto& buy_order = level->second.front();
    if(incoming.type == OrderType::Limit_Order  && 
    best_bid() < incoming.price) {
        return std::nullopt;
    }
    if(incoming.remaining_quantity == 0)    return std::nullopt;

    Quantity qty = std::min(buy_order.remaining_quantity, incoming.remaining_quantity);
    Trade trade{.sell_type = incoming.type, .sell_order_id = incoming.id, .buy_type = buy_order.type, .buy_order_id = buy_order.id, 
    .price = buy_order.price, .traded_quantity=qty};
    buy_order.filled_quantity+=qty;
    incoming.filled_quantity+=qty;

    buy_order.remaining_quantity-=qty;
    incoming.remaining_quantity-=qty;
    if(buy_order.remaining_quantity == 0) {
        index.erase(buy_order.id);
        level->second.pop_front();
    }
    if(level->second.empty())  bid.erase(level); 
    return trade;
}   
std::vector<Trade> OrderBook::submit_sell(Order& incoming) {
    std::vector<Trade> trades;
    while(auto trade = match_sell_once(incoming))
        trades.push_back(*trade);
    if(incoming.remaining_quantity > 0) {
        if(incoming.type == OrderType::Market_Order) {
            incoming.canceled_quantity += incoming.remaining_quantity;
            incoming.remaining_quantity = 0;
        } else {
            add_resting(incoming);
        }
    }
    return trades;
}

std::optional<std::vector<Trade>> OrderBook::submit(Order& order) {
    if(order.total_quantity <= 0)   return std::nullopt;
    if (order.remaining_quantity != order.total_quantity ||
        order.filled_quantity != 0 || order.canceled_quantity != 0)
        return std::nullopt;
    if(order.type == OrderType::Limit_Order && order.price <= 0)
        return std::nullopt;
    if(seen_id.contains(order.id))  return std::nullopt;
    seen_id.insert(order.id);
    if(order.side == Side::Buy) {
        return submit_buy(order);
    } else {
        return submit_sell(order);
    }
}

std::optional<Order> OrderBook::cancel(OrderId id) {
    auto found = index.find(id);
    if(found == index.end())    return std::nullopt;
    Location loc = found->second;
    loc.it->canceled_quantity += loc.it->remaining_quantity;
    loc.it->remaining_quantity = 0;

    Order copy = *loc.it;
    if(loc.side == Side::Buy) {
        auto level = bid.find(loc.price);
        level->second.erase(loc.it);
        if(level->second.empty())  bid.erase(level);
    } else {
        auto level = ask.find(loc.price);
        level->second.erase(loc.it);
        if(level->second.empty())  ask.erase(level);
    }
    index.erase(found);
    return copy;
}

std::optional<std::vector<Trade>> OrderBook::replace(OrderId id, OrderId new_id,
                                          Price price, Quantity quantity) {
    auto found = index.find(id);
    if(found == index.end())    return std::nullopt;
    if(price <= 0 || quantity <= 0) return std::nullopt;
    Location loc = found->second;
    if(loc.price == price && quantity <= loc.it->remaining_quantity) {
        loc.it->canceled_quantity += loc.it->remaining_quantity - quantity;
        loc.it->remaining_quantity = quantity;
        return std::vector<Trade>{};
    }
    if(seen_id.contains(new_id))    return std::nullopt;
    cancel(id);
    Order order{new_id,loc.side, OrderType::Limit_Order, price, quantity, 0, quantity, 0};
    return submit(order);
                                          }