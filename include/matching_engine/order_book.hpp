#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <unordered_map>
#include <vector>

namespace matching_engine {

enum class Side : std::uint8_t {
    Buy,
    Sell,
};

enum class OrderType : std::uint8_t {
    Limit,
    Market,
    Cancel,
};

struct OrderRequest {
    OrderType type{};
    Side side{};
    std::uint64_t order_id{};
    std::int64_t price{};
    std::uint64_t quantity{};
};

struct Trade {
    std::uint64_t buy_order_id{};
    std::uint64_t sell_order_id{};
    std::int64_t price{};
    std::uint64_t quantity{};
};

class OrderBook {
public:
    using TradeHandler = std::function<void(const Trade&)>;

    std::vector<Trade> process(const OrderRequest& request);
    void process(const OrderRequest& request, const TradeHandler& on_trade);

    bool cancel(std::uint64_t order_id);
    std::size_t resting_order_count() const noexcept;
    std::size_t price_level_count() const noexcept;

private:
    struct Order {
        std::uint64_t id;
        std::uint64_t quantity;
    };

    using AskOrders = std::list<Order>;
    using BidOrders = std::list<Order>;
    using Asks = std::map<std::int64_t, AskOrders>;
    using Bids = std::map<std::int64_t, BidOrders, std::greater<>>;

    struct OrderLocation {
        Side side;
        std::int64_t price;
        AskOrders::iterator ask_position;
        BidOrders::iterator bid_position;
    };

    void validate(const OrderRequest& request) const;
    void process_limit_or_market(const OrderRequest& request, const TradeHandler& on_trade);

    Asks asks_;
    Bids bids_;
    std::unordered_map<std::uint64_t, OrderLocation> order_locations_;
};

} // namespace matching_engine
