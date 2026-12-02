#include "matching_engine/order_book.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    using Clock = std::chrono::steady_clock;
    constexpr std::uint64_t iterations = 200'000;

    matching_engine::OrderBook book;
    std::vector<std::uint64_t> latency_ns;
    latency_ns.reserve(iterations * 2);

    std::uint64_t order_id = 1;
    for (std::uint64_t i = 0; i < iterations; ++i) {
        const auto ask_start = Clock::now();
        book.process({matching_engine::OrderType::Limit,
                      matching_engine::Side::Sell, order_id++, 100, 1});
        const auto ask_end = Clock::now();

        const auto market_start = Clock::now();
        const auto trades = book.process({matching_engine::OrderType::Market,
                                          matching_engine::Side::Buy, order_id++, 0, 1});
        const auto market_end = Clock::now();

        if (trades.size() != 1) {
            std::cerr << "Benchmark setup failed: expected exactly one trade\n";
            return 1;
        }
        latency_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(ask_end - ask_start).count());
        latency_ns.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 market_end - market_start)
                                 .count());
    }

    std::sort(latency_ns.begin(), latency_ns.end());
    const auto percentile = [&latency_ns](double p) {
        const auto index = static_cast<std::size_t>(p * (latency_ns.size() - 1));
        return latency_ns[index];
    };

    std::cout << "Measured " << latency_ns.size() << " individual order operations\n"
              << "Latency (ns): p50=" << percentile(0.50)
              << " p99=" << percentile(0.99)
              << " p99.9=" << percentile(0.999)
              << " max=" << latency_ns.back() << '\n'
              << "Results are environment-dependent; run an optimized build for useful numbers.\n";
}
