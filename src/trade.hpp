#pragma once
#include "order.hpp"

struct Trade {
    OrderType sell_type;
    OrderId sell_order_id;
    OrderType buy_type;
    OrderId buy_order_id;
    Price price;
    Quantity traded_quantity;
};