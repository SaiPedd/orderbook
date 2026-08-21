# Limit Order Book

A price-time priority limit order book matching engine in C++17, with a
benchmark harness and a terminal depth-of-book visualizer.

## Build and run

Needs only `g++` (or `clang++`) and `make`. No cmake, no package manager,
nothing to install.

```
make test     # build and run the test suite   (-O0 -g)
make bench    # throughput and tail latency    (-O2)
make demo     # terminal depth-of-book view    (-O2)
make clean
```

On macOS: `xcode-select --install` if `g++` is missing.
On Ubuntu/WSL: `sudo apt install build-essential`.

## Layout

```
include/orderbook/types.hpp        core types
include/orderbook/order_book.hpp   OrderBook class and contract
src/order_book.cpp                 matching engine implementation
tests/test_framework.hpp           minimal dependency-free test harness
tests/test_order_book.cpp          20 tests
bench/bench_order_book.cpp         benchmark harness
bench/depth_demo.cpp               depth-of-book visualizer
```

## Design notes

**Prices are integers, not doubles.** Floating point cannot represent most
decimal prices exactly, so two orders that should cross sometimes silently
don't, and price equality becomes unreliable. Prices here are whole numbers
of ticks; only the display layer knows where the decimal point goes.

**Arrival order uses a monotonic counter, not a timestamp.** Two orders can
land in the same nanosecond, which would leave time priority ambiguous. A
sequence number never ties.

**Price levels are a sorted `std::map`; each level is a `std::deque`.** The
map keeps best-price lookup at `begin()` in O(1) with O(log n) insertion.
The deque gives O(1) removal from the front, which is what filling the oldest
order at a price requires — a `std::vector` would make that O(n) in the size
of the level. A flat array indexed by tick offset would be faster still, at
the cost of memory and a bounded price range; see the roadmap.

**An `unordered_map` from order id to (side, price)** keeps cancellation off
the critical path — without it, cancel would scan the whole book. Keeping it
in sync across adds, fills, and cancels is where the subtle bugs live, and
several tests exist specifically to catch that.

## Two rules that are easy to get backwards

1. **Trades execute at the resting order's price, never the aggressor's.**
   A buy at 105 hitting a resting sell at 100 prints at 100. The aggressor
   gets price improvement.

2. **A buy crosses an ask only when `bid >= ask`**, and a sell crosses a bid
   only when `ask <= bid`. Inverting either comparison produces a book that
   looks correct until it silently stops matching.

## Benchmark

`make bench` pushes 1M synthetic orders through the book around a mid of
10000 ticks. Reports throughput and latency percentiles.

Measured on Apple Silicon Mac, Apple clang, `-O2`, 1M synthetic orders:

| metric | value |
|---|---|
| throughput | 9.4M orders/sec |
| latency p50 | 83 ns |
| latency p99 | 292 ns |
| latency p99.9 | 875 ns |

78% of incoming orders crossed, generating 784,142 trades against 218,034
resting orders.

p99 is the number worth quoting, not the mean — the mean hides the tail, and
the tail is what costs money. Observed `max` latency is dominated by OS
scheduling and allocator behaviour rather than the matching path, which is
why it isn't reported above.

## Roadmap

- [ ] Swap `std::map` price levels for a flat array indexed by tick offset,
      re-run the benchmark, record the before/after
- [ ] Market orders, IOC, FOK
- [ ] Self-trade prevention
- [ ] Replay from a real market data feed
