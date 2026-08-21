#pragma once

#include "orderbook/types.hpp"

#include <cstddef>
#include <deque>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace ob {

// ---------------------------------------------------------------------------
// OrderBook -- a price-time priority limit order book.
//
// YOU IMPLEMENT THIS. The declarations and the contract are here; the bodies
// are stubbed out in src/order_book.cpp. Make the tests pass.
//
// The contract, in words:
//
//   add_limit_order(order)
//     An order arrives. Assign it the next sequence number. Try to match it
//     against the opposite side of the book, best price first, and within a
//     price level, oldest order first. Every match produces a Trade. If the
//     incoming order still has quantity left after it can no longer cross,
//     the remainder RESTS on the book at its own limit price.
//
//     Returns the trades generated, in the order they occurred.
//
//   cancel(id)
//     Remove a resting order. Returns true if it was there, false otherwise.
//     Cancelling an unknown id is not an error.
//
// Two rules that are easy to get wrong:
//
//   1. Trades execute at the RESTING order's price, never the aggressor's.
//      If a buy at 105 hits a resting sell at 100, the trade prints at 100.
//      The aggressor gets price improvement. Getting this backwards is the
//      single most common bug in a first orderbook.
//
//   2. A buy crosses a sell only when buy.price >= sell.price. A sell
//      crosses a buy only when sell.price <= buy.price.
// ---------------------------------------------------------------------------
class OrderBook {
public:
    OrderBook() = default;

    // Core operations -- YOU IMPLEMENT
    std::vector<Trade> add_limit_order(Order order);
    bool cancel(OrderId id);

    // Queries -- YOU IMPLEMENT
    std::optional<Price> best_bid() const;
    std::optional<Price> best_ask() const;

    // Total resting quantity at a given price on a given side.
    // Returns 0 if the level does not exist.
    Quantity quantity_at(Side side, Price price) const;

    // Number of resting orders currently in the book.
    std::size_t size() const;

    // Depth snapshot for the visualizer. Bids descending (best first),
    // asks ascending (best first). At most `levels` entries each.
    std::vector<LevelView> bids(std::size_t levels) const;
    std::vector<LevelView> asks(std::size_t levels) const;

private:
    // -----------------------------------------------------------------
    // Data structure choice.
    //
    // A price level is a FIFO queue of orders -- first in, first to fill.
    // std::vector with pop-from-front is O(n); std::deque or std::list is
    // O(1). But a list scatters nodes across memory and wrecks cache
    // locality, which shows up in your benchmark later. Pick one and be
    // able to defend it.
    //
    // Bids are stored in DESCENDING price order (best bid = highest).
    // Asks are stored in ASCENDING price order (best ask = lowest).
    // That is what the std::greater<Price> comparator on bids_ is doing.
    //
    // Once v1 is passing and benchmarked, come back and replace these maps
    // with a flat array indexed by tick offset, then benchmark again. The
    // measured before/after is the interesting part of this project.
    // -----------------------------------------------------------------
    // std::deque, not std::vector: filling the oldest order means removing
    // from the FRONT of the level, which is O(n) on a vector and O(1) here.
    // Levels are usually small so it rarely bites, but the benchmark shows
    // it under deep books.
    using LevelQueue = std::deque<Order>;

    std::map<Price, LevelQueue, std::greater<Price>> bids_;
    std::map<Price, LevelQueue>                      asks_;

    // id -> (side, price), so cancel() does not have to scan the whole book.
    // Keeping this in sync with the maps on every add, fill and cancel is
    // where the fiddly bugs live.
    struct Locator {
        Side  side;
        Price price;
    };
    std::unordered_map<OrderId, Locator> index_;

    Sequence next_sequence_ = 0;
};

}  // namespace ob
