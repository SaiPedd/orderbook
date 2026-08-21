#include "orderbook/order_book.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace ob;
using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------
// This harness is written for you and already works. Once your matching
// engine passes the tests, `make bench` produces the numbers that go on
// your resume.
//
// Two things to be careful about before you quote any number:
//
//   1. Build with -O2 (the Makefile does). Benchmarking a debug build
//      measures nothing.
//   2. Report the percentiles, not just the mean. Mean latency hides the
//      tail, and the tail is what people actually care about. p99 is the
//      number worth putting on a resume.
// ---------------------------------------------------------------------------

struct Percentiles {
    double p50, p99, p999, max;
};

static Percentiles percentiles(std::vector<double>& xs) {
    std::sort(xs.begin(), xs.end());
    auto at = [&](double q) {
        std::size_t i = static_cast<std::size_t>(q * (xs.size() - 1));
        return xs[i];
    };
    return {at(0.50), at(0.99), at(0.999), xs.back()};
}

int main() {
    constexpr int kWarmup = 50'000;
    constexpr int kOrders = 1'000'000;

    // Synthetic order flow around a mid price of 10000 ticks.
    // Roughly half the orders cross, so the engine does real matching work
    // rather than just appending to levels.
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<int>      side_d(0, 1);
    std::normal_distribution<double>        px_d(10000.0, 15.0);
    std::uniform_int_distribution<Quantity> qty_d(1, 100);

    struct Gen { Side side; Price px; Quantity qty; };
    std::vector<Gen> flow;
    flow.reserve(kWarmup + kOrders);
    for (int i = 0; i < kWarmup + kOrders; ++i) {
        flow.push_back({
            side_d(rng) ? Side::Buy : Side::Sell,
            static_cast<Price>(px_d(rng)),
            qty_d(rng),
        });
    }

    OrderBook book;
    OrderId next_id = 1;

    for (int i = 0; i < kWarmup; ++i) {
        Order o;
        o.id = next_id++;
        o.side = flow[i].side;
        o.price = flow[i].px;
        o.quantity = flow[i].qty;
        book.add_limit_order(std::move(o));
    }

    std::vector<double> lat_ns;
    lat_ns.reserve(kOrders);

    std::size_t trade_count = 0;
    auto t0 = Clock::now();

    for (int i = kWarmup; i < kWarmup + kOrders; ++i) {
        Order o;
        o.id = next_id++;
        o.side = flow[i].side;
        o.price = flow[i].px;
        o.quantity = flow[i].qty;

        auto s = Clock::now();
        auto trades = book.add_limit_order(std::move(o));
        auto e = Clock::now();

        lat_ns.push_back(
            std::chrono::duration<double, std::nano>(e - s).count());
        trade_count += trades.size();
    }

    auto t1 = Clock::now();
    double secs = std::chrono::duration<double>(t1 - t0).count();
    auto p = percentiles(lat_ns);

    std::printf("\n");
    std::printf("orders processed   %d\n", kOrders);
    std::printf("trades generated   %zu\n", trade_count);
    std::printf("resting orders     %zu\n", book.size());
    std::printf("wall time          %.3f s\n", secs);
    std::printf("throughput         %.0f orders/sec\n", kOrders / secs);
    std::printf("\n");
    std::printf("latency p50        %.0f ns\n", p.p50);
    std::printf("latency p99        %.0f ns\n", p.p99);
    std::printf("latency p99.9      %.0f ns\n", p.p999);
    std::printf("latency max        %.0f ns\n", p.max);
    std::printf("\n");

    if (trade_count == 0) {
        std::printf("WARNING: zero trades. Matching is not implemented yet,\n"
                    "so these numbers measure nothing. Do not quote them.\n\n");
    }
    return 0;
}
