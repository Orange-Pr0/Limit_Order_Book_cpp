#pragma once
#include <cstdint>
enum class Side : std::uint8_t {
    Buy, Sell
};

enum class OrderType : std::uint8_t {
    Limit_Order, Market_Order
};

using OrderId = std::uint64_t;
using Price = std::int64_t;
using Quantity = std::int64_t;

struct Order {
    OrderId id;
    Side side;
    OrderType type;
    Price price;
    Quantity total_quantity;
    Quantity filled_quantity;
    Quantity remaining_quantity;
    Quantity canceled_quantity;

};