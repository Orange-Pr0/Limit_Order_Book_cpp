#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <random>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include "order_book.hpp"

using Clock = std::chrono::steady_clock;

struct Event {
    bool is_cancel;
    Order order;  
};

struct Workload {
    std::vector<Event> setup;   
    std::vector<Event> timed;
};

Workload make_workload(std::size_t target, std::size_t event_count, unsigned seed) {
    constexpr Price mid = 10000;
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> percent(0, 99);
    std::uniform_int_distribution<int> coin(0, 1);
    std::uniform_int_distribution<Price> distance(1, 50);  
    std::uniform_int_distribution<Quantity> size(1, 10);

    OrderBook book;   
    std::unordered_map<OrderId, Quantity> resting;
    std::vector<OrderId> ids;  
    OrderId next_id = 1;

    auto submit = [&](std::vector<Event>& out, OrderType type) {
        const Side side = coin(rng) ? Side::Buy : Side::Sell;
        Price price = 0;
        if (type == OrderType::Limit_Order) {
            price = side == Side::Buy ? mid - distance(rng) : mid + distance(rng);
        }
        const Quantity qty = size(rng);
        Order order{.id = next_id++, .side = side, .type = type, .price = price,
            .total_quantity = qty, .filled_quantity = 0,
            .remaining_quantity = qty, .canceled_quantity = 0};
        out.push_back({false, order});

        auto trades = book.submit(order);
        if (!trades) throw std::logic_error("benchmark order was rejected");
        for (const Trade& trade : *trades) {
            auto it = resting.find(side == Side::Buy ? trade.sell_order_id : trade.buy_order_id);
            it->second -= trade.traded_quantity;
            if (it->second == 0) resting.erase(it);
        }
        if (order.remaining_quantity > 0) {
            resting[order.id] = order.remaining_quantity;
            ids.push_back(order.id);
        }
    };

    auto cancel_random = [&](std::vector<Event>& out) {
        while (!ids.empty()) {
            std::uniform_int_distribution<std::size_t> pick(0, ids.size() - 1);
            const std::size_t i = pick(rng);
            const OrderId id = ids[i];
            ids[i] = ids.back();
            ids.pop_back();
            if (resting.erase(id) == 0) continue;  
            Order order{};
            order.id = id;
            out.push_back({true, order});
            book.cancel(id);
            return;
        }
    };

    Workload work;
    while (resting.size() < target) submit(work.setup, OrderType::Limit_Order);
    while (work.timed.size() < event_count) {
        if (percent(rng) < 10) submit(work.timed, OrderType::Market_Order);
        else if (resting.size() >= target) cancel_random(work.timed);
        else submit(work.timed, OrderType::Limit_Order);
    }
    return work;
}

Quantity apply(OrderBook& book, const Event& event) {
    if (event.is_cancel) {
        book.cancel(event.order.id);
        return 0;
    }
    Order order = event.order;   
    Quantity traded = 0;
    if (auto trades = book.submit(order)) {
        for (const Trade& trade : *trades) traded += trade.traded_quantity;
    }
    return traded;
}

long long nanoseconds(Clock::duration d) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(d).count();
}

long long clock_step() {
    long long best = 1'000'000;
    for (int i = 0; i < 1000; ++i) {
        const auto start = Clock::now();
        auto end = start;
        while (end == start) end = Clock::now();
        best = std::min(best, nanoseconds(end - start));
    }
    return best;
}

int main() {
#ifndef NDEBUG
    std::cerr << "warning: not a Release build, so these numbers are too slow to report\n";
#endif
    std::cerr << "clock step: " << clock_step() << " ns\n";
    std::cout << "resting_orders,run,events,events_per_sec,p50_ns,p99_ns,traded_quantity\n";

    constexpr std::size_t event_count = 1'000'000;
    for (std::size_t target : {1'000, 10'000, 100'000}) {
        const Workload work = make_workload(target, event_count, 42);

        for (int run = 1; run <= 5; ++run) {
            OrderBook book;
            for (const Event& event : work.setup) apply(book, event);
            Quantity traded = 0;
            const auto start = Clock::now();
            for (const Event& event : work.timed) traded += apply(book, event);
            const double seconds = std::chrono::duration<double>(Clock::now() - start).count();

            OrderBook latency_book;
            for (const Event& event : work.setup) apply(latency_book, event);
            std::vector<long long> latency;
            latency.reserve(work.timed.size());
            Quantity latency_traded = 0;
            for (const Event& event : work.timed) {
                const auto before = Clock::now();
                latency_traded += apply(latency_book, event);
                latency.push_back(nanoseconds(Clock::now() - before));
            }
            if (traded != latency_traded) throw std::logic_error("the two passes disagree");
            std::sort(latency.begin(), latency.end());

            std::cout << target << ',' << run << ',' << work.timed.size() << ','
                      << static_cast<long long>(work.timed.size() / seconds) << ','
                      << latency[latency.size() / 2] << ','
                      << latency[latency.size() * 99 / 100] << ','
                      << traded << '\n';
        }
    }
}
