# Limit Order Book in C++20

A single-threaded matching engine for one instrument, built to study how price and queue position determine fills and how book depth affects processing speed. It uses only the C++ standard library.

The [replay tool](src/main.cpp) reads orders from a text file and prints each trade in execution order. The [benchmark](bench/benchmark.cpp) calls the same engine directly so that file parsing and terminal output stay outside the measurements.

## Matching rules

- The best price trades first. At the same price, the earliest resting order trades first.
- An incoming order can fill partially or trade across several price levels. Unfilled limit quantity rests in the book. Unfilled market quantity is canceled.
- Reducing quantity at the same price preserves the original ID and queue position. A price change or quantity increase gives the order a new ID and loses its queue position.

## Build and run

Requires CMake 3.20 or later and a C++20 compiler. Developed on macOS with Apple clang.

```sh
cmake -S . -B build
cmake --build build
./build/lob examples/basic.txt
```

## Example

`examples/basic.txt` contains one event per line:

```
submit 1 sell limit 10050 5
submit 2 sell limit 10050 3
submit 3 sell limit 10040 4
submit 4 buy limit 10050 10
submit 5 sell limit 10050 6
submit 6 buy market 3
cancel 5
```

Order 4 buys from the cheapest seller first (order 3), then from orders 1 and 2 in the order they arrived:

```
submitted 1
submitted 2
submitted 3
submitted 4
trade 4 3 10040 4
trade 4 1 10050 5
trade 4 2 10050 1
submitted 5
submitted 6
trade 6 2 10050 2
trade 6 5 10050 1
canceled 5
```

A trade line reads `trade <buy ID> <sell ID> <price> <quantity>`.

### Event format

| Event | Format |
|---|---|
| Limit order | `submit <id> <buy\|sell> limit <price> <quantity>` |
| Market order | `submit <id> <buy\|sell> market <quantity>` |
| Cancel | `cancel <id>` |
| Replace | `replace <id> <new id> <new price> <new remaining quantity>` |

Prices are whole numbers of ticks, where 1 tick is $0.01, so `10050` is $100.50. Lines that can't be read are skipped with a warning on standard error.

## Design

| Container | Used for | Why |
|---|---|---|
| `std::map` | Price levels on each side | Keeps prices sorted, so the best price is always first |
| `std::list` | Orders waiting at one price | First in, first out, and an order can be removed from anywhere without moving the others |
| `std::unordered_map` | Order ID to location in the book | Finds an order to cancel without searching the book |

With P price levels on a side:

| Operation | Cost |
|---|---|
| Best bid or ask | O(1) |
| Add an order to the book | O(log P) |
| Each trade | O(1) on average |
| Cancel | O(log P) |

Cancel finds the order in O(1) on average. The O(log P) comes from looking up its price level. Storing an iterator to the level would remove that lookup, but the simpler version was kept because log P stays small.

Prices are integers rather than floating-point numbers, so comparing them is exact.

The full matching rules and the invariants the book must satisfy are in [Rules.md](Rules.md).

## Tests

```sh
./build/tests
```

The tests cover both sides of the book: matching, priority, partial fills, rejected orders, cancel and replace. The program exits with a nonzero code if any check fails.

To run them with AddressSanitizer and UndefinedBehaviorSanitizer:

```sh
cmake -S . -B build-asan -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -g"
cmake --build build-asan
./build-asan/tests
```

The `.expected` files in `examples/` hold the correct replay output. This prints nothing if the output still matches:

```sh
./build/lob examples/basic.txt | diff - examples/basic.expected
```

## Benchmark

With about **10,000 resting orders**, the engine processed **9.8 million order events per second** in the throughput test. Median latency was **under 100 ns** in a separate replay of the same workload. Each submission or cancellation counts as one event, even when a submission produces several trades.

Across five runs at this depth, throughput ranged from 9.5 to 9.9 million events per second. All five latency runs recorded a p50 of 84 ns. The table preserves the recorded values for comparison across book sizes.

| Target resting orders | Order events/second | Median latency (p50) | 99th percentile (p99) |
| ---: | ---: | ---: | ---: |
| 1,000 | 11,687,920 | 83 ns | 250 ns |
| 10,000 | 9,795,454 | 84 ns | 250 ns |
| 100,000 | 8,209,913 | 125 ns | 375 ns |

Each column reports the median of five runs from the [raw CSV](results/benchmark.csv). With 100 times as many resting orders, throughput fell by about 30% and p99 rose from 250 to 375 ns. The largest book also showed the most variation, with throughput ranging from 5.10 to 8.74 million events per second.

### Reproduce the experiment

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --target bench
./build-release/bench > benchmark-local.csv
```

For each book size, the benchmark pre-generates one million events with seed 42 and replays the same sequence five times. Each run starts with a prefilled book. One pass times the entire sequence for throughput. A second pass starts from a fresh copy of the setup and times individual events for latency. The benchmark checks that both passes trade the same total quantity.

About 10% of events are market orders. Limit orders and cancellations keep the resting count near its target. Buy and sell limits occupy separate ranges of 50 price levels per side, so only market orders initiate trades. This experiment varies queue depth and excludes replacements, crossing limit orders, and network traffic.

### Interpreting latency

The recorded percentiles cluster near multiples of 42 ns. That pattern suggests 84 ns may represent only two clock ticks, so the summary reports p50 as **under 100 ns**. The benchmark prints the measured clock step to standard error, but the CSV does not record it. The exact resolution of these runs is therefore unknown.

Individual timings include clock overhead. The CSV also omits hardware and compiler details. For local comparisons, record those details and the clock step alongside each run.

## Next steps

- Compare randomized event sequences against a simpler reference implementation.
- Simulate a moving fair value and compare fixed-spread and inventory-aware quotes on held-out random seeds.
