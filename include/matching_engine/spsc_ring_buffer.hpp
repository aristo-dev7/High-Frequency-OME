#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace matching_engine {

template <typename T, std::size_t Capacity>
class SpscRingBuffer {
    static_assert(Capacity > 0, "Capacity must be greater than zero");
    static_assert(std::is_trivially_copyable_v<T>,
                  "SpscRingBuffer requires trivially copyable values");
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "SpscRingBuffer requires lock-free 64-bit atomics");

public:
    bool try_push(const T& value) noexcept {
        const auto head = head_.load(std::memory_order_relaxed);
        const auto tail = tail_.load(std::memory_order_acquire);
        if (head - tail == Capacity) {
            return false;
        }

        slots_[head % Capacity] = value;
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    bool try_pop(T& value) noexcept {
        const auto tail = tail_.load(std::memory_order_relaxed);
        const auto head = head_.load(std::memory_order_acquire);
        if (tail == head) {
            return false;
        }

        value = slots_[tail % Capacity];
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

private:
    std::array<T, Capacity> slots_{};
    alignas(64) std::atomic<std::uint64_t> head_{0};
    alignas(64) std::atomic<std::uint64_t> tail_{0};
};

} // namespace matching_engine
