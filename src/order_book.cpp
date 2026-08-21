#include "orderbook/order_book.hpp"

#include <algorithm>

namespace ob {

// ---------------------------------------------------------------------------
// add_limit_order
//
// The incoming ("aggressor") order is matched against the opposite side of
// the book, best price first, oldest order first within a price level. Any
// unfilled remainder rests on the book at its own limit price.
//
// The buy and sell branches are written out separately rather than shared
// through a template. They are near-mirror images -- the only differences
// are which map is consulted and the direction of the price comparison --
// but spelling both out keeps the crossing condition visible, and that
// condition is the easiest thing in the whole engine to get backwards.
// ---------------------------------------------------------------------------
std::vector<Trade> OrderBook::add_limit_order(Order order) {
    std::vector<Trade> trades;

    // Arrival stamp. Monotonic counter, not a clock: two orders can share a
    // nanosecond, and then time priority would be ambiguous.
    order.sequence = next_sequence_++;

    if (order.side == Side::Buy) {
        // A buy crosses an ask when it is willing to pay at least the ask.
        while (order.quantity > 0 && !asks_.empty()) {
            auto level = asks_.begin();           // lowest ask (map is ascending)
            if (level->first > order.price) break;  // best ask is too expensive

            auto& queue = level->second;
            while (order.quantity > 0 && !queue.empty()) {
                Order& resting = queue.front();     // oldest at this price
                const Quantity fill = std::min(order.quantity, resting.quantity);

                // Price is the RESTING order's, not the aggressor's.
                trades.push_back(Trade{order.id, resting.id, level->first, fill});

                order.quantity   -= fill;
                resting.quantity -= fill;

                if (resting.quantity == 0) {
                    index_.erase(resting.id);
                    queue.pop_front();
                }
            }

            if (queue.empty()) {
                asks_.erase(level);  // safe: we re-take begin() next iteration
            }
        }
    } else {
        // A sell crosses a bid when it is willing to accept at most the bid.
        while (order.quantity > 0 && !bids_.empty()) {
            auto level = bids_.begin();           // highest bid (map is descending)
            if (level->first < order.price) break;  // best bid is too cheap

            auto& queue = level->second;
            while (order.quantity > 0 && !queue.empty()) {
                Order& resting = queue.front();
                const Quantity fill = std::min(order.quantity, resting.quantity);

                trades.push_back(Trade{order.id, resting.id, level->first, fill});

                order.quantity   -= fill;
                resting.quantity -= fill;

                if (resting.quantity == 0) {
                    index_.erase(resting.id);
                    queue.pop_front();
                }
            }

            if (queue.empty()) {
                bids_.erase(level);
            }
        }
    }

    // Whatever could not be filled now rests.
    if (order.quantity > 0) {
        if (order.side == Side::Buy) {
            bids_[order.price].push_back(order);
        } else {
            asks_[order.price].push_back(order);
        }
        index_[order.id] = Locator{order.side, order.price};
    }

    return trades;
}


bool OrderBook::cancel(OrderId id) {
    auto it = index_.find(id);
    if (it == index_.end()) {
        return false;  // never existed, or already fully filled
    }

    const Side  side  = it->second.side;
    const Price price = it->second.price;

    auto drop_from = [&](auto& levels) {
        auto level = levels.find(price);
        if (level == levels.end()) return;

        auto& queue = level->second;
        auto pos = std::find_if(queue.begin(), queue.end(),
                                [id](const Order& o) { return o.id == id; });
        if (pos != queue.end()) {
            queue.erase(pos);
        }
        if (queue.empty()) {
            levels.erase(level);
        }
    };

    if (side == Side::Buy) {
        drop_from(bids_);
    } else {
        drop_from(asks_);
    }

    index_.erase(it);
    return true;
}


std::optional<Price> OrderBook::best_bid() const {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;   // descending map -> highest price
}


std::optional<Price> OrderBook::best_ask() const {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;   // ascending map -> lowest price
}


Quantity OrderBook::quantity_at(Side side, Price price) const {
    auto sum_level = [](const auto& levels, Price px) -> Quantity {
        auto level = levels.find(px);
        if (level == levels.end()) return 0;

        Quantity total = 0;
        for (const Order& o : level->second) {
            total += o.quantity;
        }
        return total;
    };

    return side == Side::Buy ? sum_level(bids_, price)
                             : sum_level(asks_, price);
}


std::size_t OrderBook::size() const {
    return index_.size();
}


template <typename Levels>
static std::vector<LevelView> snapshot(const Levels& levels, std::size_t want) {
    std::vector<LevelView> out;
    out.reserve(std::min(want, levels.size()));

    for (const auto& [price, queue] : levels) {
        if (out.size() == want) break;

        LevelView v;
        v.price       = price;
        v.order_count = queue.size();
        for (const Order& o : queue) {
            v.total_qty += o.quantity;
        }
        out.push_back(v);
    }
    return out;
}


std::vector<LevelView> OrderBook::bids(std::size_t levels) const {
    return snapshot(bids_, levels);
}


std::vector<LevelView> OrderBook::asks(std::size_t levels) const {
    return snapshot(asks_, levels);
}

}  // namespace ob
