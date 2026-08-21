#include "orderbook/order_book.hpp"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace ob;

// Terminal depth-of-book view. Bids on the left growing outward, asks on the
// right, spread in the middle -- the standard shape you see on a trading
// terminal.

static std::string bar(Quantity qty, Quantity scale, int width) {
    if (scale == 0) return std::string();
    int n = static_cast<int>((static_cast<double>(qty) / scale) * width);
    n = std::clamp(n, qty > 0 ? 1 : 0, width);
    return std::string(static_cast<std::size_t>(n), '#');
}

static void render(const OrderBook& book, std::size_t depth) {
    auto bids = book.bids(depth);
    auto asks = book.asks(depth);

    Quantity scale = 0;
    for (auto& l : bids) scale = std::max(scale, l.total_qty);
    for (auto& l : asks) scale = std::max(scale, l.total_qty);

    constexpr int kWidth = 28;

    std::printf("\n");
    std::printf("%*s %8s  %-8s %s\n", kWidth, "BID SIZE", "BID", "ASK", "ASK SIZE");
    std::printf("%s\n", std::string(kWidth + 28, '-').c_str());

    for (std::size_t i = 0; i < depth; ++i) {
        std::string lbar, rbar, bpx, apx;

        if (i < bids.size()) {
            lbar = bar(bids[i].total_qty, scale, kWidth);
            std::reverse(lbar.begin(), lbar.end());
            bpx  = std::to_string(bids[i].price);
        }
        if (i < asks.size()) {
            rbar = bar(asks[i].total_qty, scale, kWidth);
            apx  = std::to_string(asks[i].price);
        }

        std::printf("%*s %8s  %-8s %s\n",
                    kWidth, lbar.c_str(), bpx.c_str(), apx.c_str(), rbar.c_str());
    }

    auto bb = book.best_bid();
    auto ba = book.best_ask();
    std::printf("%s\n", std::string(kWidth + 28, '-').c_str());
    if (bb && ba) {
        std::printf("  spread %ld    mid %.1f    resting orders %zu\n\n",
                    static_cast<long>(*ba - *bb),
                    (*ba + *bb) / 2.0,
                    book.size());
    } else {
        std::printf("  one-sided book    resting orders %zu\n\n", book.size());
    }
}

int main() {
    std::mt19937_64 rng(7);
    std::uniform_int_distribution<int>      side_d(0, 1);
    std::normal_distribution<double>        px_d(10000.0, 8.0);
    std::uniform_int_distribution<Quantity> qty_d(1, 60);

    OrderBook book;
    OrderId next_id = 1;
    std::size_t total_trades = 0;

    for (int i = 0; i < 4000; ++i) {
        Order o;
        o.id       = next_id++;
        o.side     = side_d(rng) ? Side::Buy : Side::Sell;
        o.price    = static_cast<Price>(px_d(rng));
        o.quantity = qty_d(rng);
        total_trades += book.add_limit_order(std::move(o)).size();
    }

    std::printf("\n  4,000 synthetic orders -> %zu trades\n", total_trades);
    render(book, 10);
    return 0;
}
