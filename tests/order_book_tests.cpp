#include "matching_engine/order_book.hpp"
#include "matching_engine/spsc_ring_buffer.hpp"

#include <atomic>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {

using matching_engine::OrderBook;
using matching_engine::OrderRequest;
using matching_engine::OrderType;
using matching_engine::Side;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

OrderRequest limit(Side side, std::uint64_t id, std::int64_t price, std::uint64_t quantity) {
    return {OrderType::Limit, side, id, price, quantity};
}

void test_price_then_time_priority() {
    OrderBook book;
    book.process(limit(Side::Sell, 1, 101, 2));
    book.process(limit(Side::Sell, 2, 100, 1));
    book.process(limit(Side::Sell, 3, 100, 2));

    const auto trades = book.process(limit(Side::Buy, 4, 101, 4));
    require(trades.size() == 3, "expected three fills across two price levels");
    require(trades[0].sell_order_id == 2 && trades[0].price == 100 &&
                trades[0].quantity == 1,
            "best price must match first");
    require(trades[1].sell_order_id == 3 && trades[1].quantity == 2,
            "older order at the same price must match first");
    require(trades[2].sell_order_id == 1 && trades[2].price == 101 &&
                trades[2].quantity == 1,
            "remaining quantity must continue to the next price");
    require(book.resting_order_count() == 1, "unfilled quantity must remain in the book");
    require(book.price_level_count() == 1, "empty price levels must be removed");
}

void test_partial_fill_and_cancel() {
    OrderBook book;
    book.process(limit(Side::Buy, 10, 99, 5));

    const auto trades = book.process(limit(Side::Sell, 11, 99, 2));
    require(trades.size() == 1 && trades[0].buy_order_id == 10 &&
                trades[0].quantity == 2,
            "incoming sell must partially fill the resting buy");
    require(book.resting_order_count() == 1, "partially filled order must remain");
    require(book.cancel(10), "known order should cancel");
    require(!book.cancel(10), "cancelled order should no longer be present");
    require(book.resting_order_count() == 0 && book.price_level_count() == 0,
            "cancel must remove order and empty level");

    book.process(limit(Side::Buy, 12, 98, 1));
    book.process({OrderType::Cancel, Side::Buy, 12, 0, 0});
    require(book.resting_order_count() == 0, "cancel request must remove its order");
}

void test_market_order_does_not_rest() {
    OrderBook book;
    book.process(limit(Side::Sell, 20, 102, 3));
    const auto trades = book.process({OrderType::Market, Side::Buy, 21, 0, 5});
    require(trades.size() == 1 && trades[0].quantity == 3 && trades[0].price == 102,
            "market order should execute available liquidity");
    require(book.resting_order_count() == 0, "unfilled market quantity must not rest");
}

void test_invalid_requests_are_reported() {
    OrderBook book;
    bool invalid_quantity_reported = false;
    try {
        book.process(limit(Side::Buy, 30, 100, 0));
    } catch (const std::invalid_argument&) {
        invalid_quantity_reported = true;
    }
    require(invalid_quantity_reported, "zero quantity must be rejected");

    bool duplicate_reported = false;
    book.process(limit(Side::Buy, 31, 100, 1));
    try {
        book.process(limit(Side::Sell, 31, 101, 1));
    } catch (const std::invalid_argument&) {
        duplicate_reported = true;
    }
    require(duplicate_reported, "duplicate resting order ID must be rejected");
}

void test_spsc_ring_buffer() {
    matching_engine::SpscRingBuffer<std::uint64_t, 4> queue;
    std::uint64_t value = 0;
    require(!queue.try_pop(value), "new queue must be empty");
    for (std::uint64_t i = 1; i <= 4; ++i) {
        require(queue.try_push(i), "queue should accept values up to capacity");
    }
    require(!queue.try_push(5), "full queue must report backpressure");
    for (std::uint64_t i = 1; i <= 4; ++i) {
        require(queue.try_pop(value) && value == i, "queue must preserve FIFO order");
    }
    require(!queue.try_pop(value), "drained queue must be empty");

    constexpr std::uint64_t item_count = 100'000;
    matching_engine::SpscRingBuffer<std::uint64_t, 256> concurrent_queue;
    std::atomic<bool> consumer_ok{true};
    std::thread consumer([&] {
        for (std::uint64_t expected = 0; expected < item_count;) {
            if (concurrent_queue.try_pop(value)) {
                if (value != expected) {
                    consumer_ok.store(false, std::memory_order_relaxed);
                }
                ++expected;
            }
        }
    });
    for (std::uint64_t i = 0; i < item_count;) {
        if (concurrent_queue.try_push(i)) {
            ++i;
        }
    }
    consumer.join();
    require(consumer_ok.load(std::memory_order_relaxed),
            "concurrent producer and consumer must preserve sequence");
}

} // namespace

int main() {
    try {
        test_price_then_time_priority();
        test_partial_fill_and_cancel();
        test_market_order_does_not_rest();
        test_invalid_requests_are_reported();
        test_spsc_ring_buffer();
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All matching engine tests passed\n";
    return 0;
}
