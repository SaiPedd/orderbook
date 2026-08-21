#pragma once

#include <cstdint>
#include <string>

namespace ob {

// ---------------------------------------------------------------------------
// Prices are INTEGERS, not doubles.
//
// This is the first real design decision in the project and it is not
// stylistic. Floating point cannot represent most decimal prices exactly,
// so 0.1 + 0.2 != 0.3. In a matching engine that means two orders that
// should cross sometimes don't, and equality comparisons on price become
// unreliable. Every real exchange represents price as an integer number of
// ticks.
//
// Here, Price is in ticks. If your instrument trades in cents, a Price of
// 10025 means $100.25. The book never needs to know that -- only the
// display layer does.
//
// Be ready for "why integer prices?" in an interview. It is one of the most
// common questions asked about this project.
// ---------------------------------------------------------------------------
using Price    = std::int64_t;
using Quantity = std::uint64_t;
using OrderId  = std::uint64_t;

// Monotonically increasing arrival counter. This is what gives you the
// "time" half of price-time priority. Using a wall clock timestamp instead
// is a trap: two orders can land in the same nanosecond, and then your
// ordering is ambiguous. A sequence number never ties.
using Sequence = std::uint64_t;

enum class Side : std::uint8_t {
    Buy,
    Sell,
};

inline Side opposite(Side s) {
    return s == Side::Buy ? Side::Sell : Side::Buy;
}

inline const char* to_string(Side s) {
    return s == Side::Buy ? "BUY" : "SELL";
}

struct Order {
    OrderId  id       = 0;
    Side     side     = Side::Buy;
    Price    price    = 0;
    Quantity quantity = 0;  // remaining, unfilled quantity
    Sequence sequence = 0;  // arrival order, set by the book

    bool is_filled() const { return quantity == 0; }
};

struct Trade {
    OrderId  aggressor_id = 0;  // the incoming order that crossed
    OrderId  resting_id   = 0;  // the order that was already on the book
    Price    price        = 0;  // always the RESTING order's price
    Quantity quantity     = 0;

    bool operator==(const Trade& o) const {
        return aggressor_id == o.aggressor_id
            && resting_id   == o.resting_id
            && price        == o.price
            && quantity     == o.quantity;
    }
};

// A single aggregated price level, for depth snapshots / the visualizer.
struct LevelView {
    Price    price       = 0;
    Quantity total_qty   = 0;
    std::size_t order_count = 0;
};

}  // namespace ob
