#include "orderbook/order_book.hpp"
#include "test_framework.hpp"

using namespace ob;

// Small helper so tests read like intent, not boilerplate.
static Order mk(OrderId id, Side side, Price px, Quantity qty) {
    Order o;
    o.id       = id;
    o.side     = side;
    o.price    = px;
    o.quantity = qty;
    return o;
}

// ---------------------------------------------------------------------------
// Resting -- orders that do not cross just sit on the book.
// Start here. These should be the first tests you turn green.
// ---------------------------------------------------------------------------

TEST(empty_book_has_no_best_prices) {
    OrderBook book;
    CHECK(!book.best_bid().has_value());
    CHECK(!book.best_ask().has_value());
    CHECK_EQ(book.size(), std::size_t{0});
}

TEST(single_bid_rests_and_sets_best_bid) {
    OrderBook book;
    auto trades = book.add_limit_order(mk(1, Side::Buy, 100, 50));

    CHECK_EQ(trades.size(), std::size_t{0});
    CHECK_EQ(book.size(), std::size_t{1});
    REQUIRE(book.best_bid().has_value());
    CHECK_EQ(book.best_bid().value(), Price{100});
    CHECK(!book.best_ask().has_value());
    CHECK_EQ(book.quantity_at(Side::Buy, 100), Quantity{50});
}

TEST(bid_and_ask_that_do_not_cross_both_rest) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy,  100, 50));
    auto trades = book.add_limit_order(mk(2, Side::Sell, 101, 50));

    CHECK_EQ(trades.size(), std::size_t{0});
    CHECK_EQ(book.size(), std::size_t{2});
    CHECK_EQ(book.best_bid().value(), Price{100});
    CHECK_EQ(book.best_ask().value(), Price{101});
}

TEST(best_bid_is_the_highest_and_best_ask_the_lowest) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy,  99,  10));
    book.add_limit_order(mk(2, Side::Buy,  101, 10));
    book.add_limit_order(mk(3, Side::Buy,  100, 10));

    book.add_limit_order(mk(4, Side::Sell, 105, 10));
    book.add_limit_order(mk(5, Side::Sell, 103, 10));
    book.add_limit_order(mk(6, Side::Sell, 104, 10));

    CHECK_EQ(book.best_bid().value(), Price{101});
    CHECK_EQ(book.best_ask().value(), Price{103});
}

// ---------------------------------------------------------------------------
// Matching -- the core of the project.
// ---------------------------------------------------------------------------

TEST(exact_size_cross_fully_fills_both_and_empties_book) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 50));
    auto trades = book.add_limit_order(mk(2, Side::Buy, 100, 50));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].aggressor_id, OrderId{2});
    CHECK_EQ(trades[0].resting_id,   OrderId{1});
    CHECK_EQ(trades[0].price,        Price{100});
    CHECK_EQ(trades[0].quantity,     Quantity{50});
    CHECK_EQ(book.size(), std::size_t{0});
}

TEST(trade_prints_at_the_resting_price_not_the_aggressor_price) {
    // A buyer willing to pay 105 hits a resting offer at 100.
    // The trade happens at 100. The buyer gets price improvement.
    // If this test fails you have the price the wrong way round.
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 50));
    auto trades = book.add_limit_order(mk(2, Side::Buy, 105, 50));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].price, Price{100});
}

TEST(aggressor_larger_than_resting_leaves_remainder_on_book) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 30));
    auto trades = book.add_limit_order(mk(2, Side::Buy, 100, 50));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].quantity, Quantity{30});

    // 20 of the buy is unfilled and now rests as the best bid.
    CHECK_EQ(book.size(), std::size_t{1});
    CHECK_EQ(book.best_bid().value(), Price{100});
    CHECK_EQ(book.quantity_at(Side::Buy, 100), Quantity{20});
    CHECK(!book.best_ask().has_value());
}

TEST(resting_larger_than_aggressor_is_partially_filled_and_stays) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 50));
    auto trades = book.add_limit_order(mk(2, Side::Buy, 100, 20));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].quantity, Quantity{20});

    CHECK_EQ(book.size(), std::size_t{1});
    CHECK_EQ(book.quantity_at(Side::Sell, 100), Quantity{30});
}

TEST(time_priority_oldest_order_at_a_price_fills_first) {
    // Three sells at the same price. A buy for 10 must hit order 1,
    // the one that arrived first. This is the "time" in price-time priority.
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 10));
    book.add_limit_order(mk(2, Side::Sell, 100, 10));
    book.add_limit_order(mk(3, Side::Sell, 100, 10));

    auto trades = book.add_limit_order(mk(4, Side::Buy, 100, 10));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].resting_id, OrderId{1});
    CHECK_EQ(book.quantity_at(Side::Sell, 100), Quantity{20});
}

TEST(aggressor_sweeps_multiple_orders_at_one_price_in_arrival_order) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 10));
    book.add_limit_order(mk(2, Side::Sell, 100, 10));
    book.add_limit_order(mk(3, Side::Sell, 100, 10));

    auto trades = book.add_limit_order(mk(4, Side::Buy, 100, 25));

    REQUIRE_EQ(trades.size(), std::size_t{3});
    CHECK_EQ(trades[0].resting_id, OrderId{1});
    CHECK_EQ(trades[1].resting_id, OrderId{2});
    CHECK_EQ(trades[2].resting_id, OrderId{3});
    CHECK_EQ(trades[0].quantity, Quantity{10});
    CHECK_EQ(trades[1].quantity, Quantity{10});
    CHECK_EQ(trades[2].quantity, Quantity{5});

    // Order 3 has 5 left resting.
    CHECK_EQ(book.quantity_at(Side::Sell, 100), Quantity{5});
    CHECK(!book.best_bid().has_value());
}

TEST(aggressor_sweeps_multiple_price_levels_best_price_first) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 102, 10));
    book.add_limit_order(mk(2, Side::Sell, 100, 10));
    book.add_limit_order(mk(3, Side::Sell, 101, 10));

    // Buyer willing to pay up to 102 for 30. Should fill 100, then 101,
    // then 102 -- cheapest first.
    auto trades = book.add_limit_order(mk(4, Side::Buy, 102, 30));

    REQUIRE_EQ(trades.size(), std::size_t{3});
    CHECK_EQ(trades[0].price, Price{100});
    CHECK_EQ(trades[1].price, Price{101});
    CHECK_EQ(trades[2].price, Price{102});
    CHECK_EQ(book.size(), std::size_t{0});
}

TEST(aggressor_stops_at_its_limit_and_rests_the_remainder) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 10));
    book.add_limit_order(mk(2, Side::Sell, 105, 10));

    // Willing to pay only up to 101, wants 30.
    // Fills 10 at 100, cannot touch 105, rests 20 at 101.
    auto trades = book.add_limit_order(mk(3, Side::Buy, 101, 30));

    REQUIRE_EQ(trades.size(), std::size_t{1});
    CHECK_EQ(trades[0].price, Price{100});
    CHECK_EQ(book.best_bid().value(), Price{101});
    CHECK_EQ(book.quantity_at(Side::Buy, 101), Quantity{20});
    CHECK_EQ(book.best_ask().value(), Price{105});
}

TEST(selling_into_resting_bids_hits_highest_bid_first) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy, 98,  10));
    book.add_limit_order(mk(2, Side::Buy, 100, 10));
    book.add_limit_order(mk(3, Side::Buy, 99,  10));

    auto trades = book.add_limit_order(mk(4, Side::Sell, 98, 25));

    REQUIRE_EQ(trades.size(), std::size_t{3});
    CHECK_EQ(trades[0].price, Price{100});
    CHECK_EQ(trades[1].price, Price{99});
    CHECK_EQ(trades[2].price, Price{98});
}

// ---------------------------------------------------------------------------
// Cancel
// ---------------------------------------------------------------------------

TEST(cancel_removes_a_resting_order) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy, 100, 50));

    CHECK(book.cancel(1));
    CHECK_EQ(book.size(), std::size_t{0});
    CHECK(!book.best_bid().has_value());
}

TEST(cancel_unknown_id_returns_false) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy, 100, 50));
    CHECK(!book.cancel(999));
    CHECK_EQ(book.size(), std::size_t{1});
}

TEST(cancel_a_filled_order_returns_false) {
    // Once an order is fully filled it is gone. Cancelling it is a no-op.
    // If this fails, you are not erasing filled orders from index_.
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 10));
    book.add_limit_order(mk(2, Side::Buy,  100, 10));

    CHECK(!book.cancel(1));
}

TEST(cancel_preserves_time_priority_of_the_others) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Sell, 100, 10));
    book.add_limit_order(mk(2, Side::Sell, 100, 10));
    book.add_limit_order(mk(3, Side::Sell, 100, 10));

    CHECK(book.cancel(2));

    auto trades = book.add_limit_order(mk(4, Side::Buy, 100, 20));
    REQUIRE_EQ(trades.size(), std::size_t{2});
    CHECK_EQ(trades[0].resting_id, OrderId{1});
    CHECK_EQ(trades[1].resting_id, OrderId{3});
}

TEST(cancelling_the_last_order_at_a_level_removes_the_level) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy, 100, 10));
    book.add_limit_order(mk(2, Side::Buy, 99,  10));

    CHECK(book.cancel(1));
    CHECK_EQ(book.best_bid().value(), Price{99});
    CHECK_EQ(book.quantity_at(Side::Buy, 100), Quantity{0});
}

// ---------------------------------------------------------------------------
// Depth snapshots -- needed by the visualizer.
// ---------------------------------------------------------------------------

TEST(depth_aggregates_quantity_and_count_per_level) {
    OrderBook book;
    book.add_limit_order(mk(1, Side::Buy, 100, 10));
    book.add_limit_order(mk(2, Side::Buy, 100, 15));
    book.add_limit_order(mk(3, Side::Buy, 99,  20));

    auto d = book.bids(10);
    REQUIRE_EQ(d.size(), std::size_t{2});
    CHECK_EQ(d[0].price,       Price{100});
    CHECK_EQ(d[0].total_qty,   Quantity{25});
    CHECK_EQ(d[0].order_count, std::size_t{2});
    CHECK_EQ(d[1].price,       Price{99});
    CHECK_EQ(d[1].total_qty,   Quantity{20});
}

TEST(depth_respects_the_level_limit) {
    OrderBook book;
    for (int i = 0; i < 10; ++i) {
        book.add_limit_order(mk(i + 1, Side::Sell, 100 + i, 10));
    }
    auto d = book.asks(3);
    REQUIRE_EQ(d.size(), std::size_t{3});
    CHECK_EQ(d[0].price, Price{100});
    CHECK_EQ(d[2].price, Price{102});
}

// ---------------------------------------------------------------------------

int main() {
    return tf::run_all();
}
