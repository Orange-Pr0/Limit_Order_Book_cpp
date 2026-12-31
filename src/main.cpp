#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include "order_book.hpp"

static void print_trades(const std::vector<Trade>& trades) {
    for (const auto& trade : trades) {
        std::cout << "trade " << trade.buy_order_id << ' ' << trade.sell_order_id
                  << ' ' << trade.price << ' ' << trade.traded_quantity << '\n';
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "usage: lob <events file>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "error: cannot open " << argv[1] << "\n";
        return 1;
    }

    OrderBook book;
    std::string line;
    int line_number = 0;

    while (std::getline(file, line)) {
        ++line_number;
        std::istringstream in(line);
        std::string action;
        if (!(in >> action)) continue; 

        bool readable = false;        

        if (action == "cancel") {
            OrderId id;
            if ((in >> id) && (in >> std::ws).eof()) {
                readable = true;
                if (book.cancel(id)) {
                    std::cout << "canceled " << id << "\n";
                } else {
                    std::cout << "rejected cancel " << id << "\n";
                }
            }
        } else if (action == "submit") {
            Order order{};
            std::string side, type;
            if (in >> order.id >> side >> type &&
                (side == "buy" || side == "sell") &&
                (type == "market" || (type == "limit" && (in >> order.price))) &&
                (in >> order.total_quantity) && (in >> std::ws).eof()) {
                readable = true;
                order.side = side == "buy" ? Side::Buy : Side::Sell;
                order.type = type == "limit" ? OrderType::Limit_Order : OrderType::Market_Order;
                order.remaining_quantity = order.total_quantity;
                if (auto trades = book.submit(order)) {
                    std::cout << "submitted " << order.id << '\n';
                    print_trades(*trades);
                } else {
                    std::cout << "rejected submit " << order.id << '\n';
                }
            }
        } else if (action == "replace") {
            OrderId id, new_id;
            Price price;
            Quantity quantity;
            if ((in >> id >> new_id >> price >> quantity) && (in >> std::ws).eof()) {
                readable = true;
                if (auto trades = book.replace(id, new_id, price, quantity)) {
                    std::cout << "replaced " << id << '\n';
                    print_trades(*trades);
                } else {
                    std::cout << "rejected replace " << id << '\n';
                }
            }
        }

        if (!readable) {
            std::cerr << "warning: line " << line_number << " skipped: " << line << "\n";
        }
    }
}
