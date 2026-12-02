#include "matching_engine/order_book.hpp"

#include <iterator>
#include <stdexcept>
#include <utility>

namespace matching_engine {

std::vector<Trade> OrderBook::process(const OrderRequest& request) {
    std::vector<Trade> trades;
    process(request, [&trades](const Trade& trade) { trades.push_back(trade); });
    return trades;
}

void OrderBook::process(const OrderRequest& request, const TradeHandler& on_trade) {
    validate(request);
    if (request.type != OrderType::Cancel && !on_trade) {
        throw std::invalid_argument("trade handler must be callable");
    }

    if (request.type == OrderType::Cancel) {
        if (!cancel(request.order_id)) {
            throw std::invalid_argument("cannot cancel an unknown order");
        }
        return;
    }

    if (order_locations_.contains(request.order_id)) {
        throw std::invalid_argument("order ID is already resting in the book");
    }

    process_limit_or_market(request, on_trade);
}

bool OrderBook::cancel(std::uint64_t order_id) {
    const auto location = order_locations_.find(order_id);
    if (location == order_locations_.end()) {
        return false;
    }

    if (location->second.side == Side::Sell) {
        const auto level = asks_.find(location->second.price);
        level->second.erase(location->second.ask_position);
        if (level->second.empty()) {
            asks_.erase(level);
        }
    } else {
        const auto level = bids_.find(location->second.price);
        level->second.erase(location->second.bid_position);
        if (level->second.empty()) {
            bids_.erase(level);
        }
    }
    order_locations_.erase(location);
    return true;
}

std::size_t OrderBook::resting_order_count() const noexcept {
    return order_locations_.size();
}

std::size_t OrderBook::price_level_count() const noexcept {
    return asks_.size() + bids_.size();
}

void OrderBook::validate(const OrderRequest& request) const {
    if (request.order_id == 0) {
        throw std::invalid_argument("order ID must be non-zero");
    }
    if (request.side != Side::Buy && request.side != Side::Sell) {
        throw std::invalid_argument("order side is invalid");
    }
    if (request.type != OrderType::Limit &&
        request.type != OrderType::Market &&
        request.type != OrderType::Cancel) {
        throw std::invalid_argument("order type is invalid");
    }
    if (request.type == OrderType::Cancel) {
        return;
    }
    if (request.quantity == 0) {
        throw std::invalid_argument("order quantity must be greater than zero");
    }
    if (request.type == OrderType::Limit && request.price <= 0) {
        throw std::invalid_argument("limit price must be greater than zero");
    }
}

void OrderBook::process_limit_or_market(
    const OrderRequest& request,
    const TradeHandler& on_trade) {
    auto remaining = request.quantity;

    if (request.side == Side::Buy) {
        while (remaining > 0 && !asks_.empty()) {
            auto level = asks_.begin();
            if (request.type == OrderType::Limit && level->first > request.price) {
                break;
            }

            auto& maker = level->second.front();
            const auto quantity = remaining < maker.quantity ? remaining : maker.quantity;
            on_trade(Trade{request.order_id, maker.id, level->first, quantity});
            remaining -= quantity;
            maker.quantity -= quantity;

            if (maker.quantity == 0) {
                order_locations_.erase(maker.id);
                level->second.pop_front();
                if (level->second.empty()) {
                    asks_.erase(level);
                }
            }
        }
    } else {
        while (remaining > 0 && !bids_.empty()) {
            auto level = bids_.begin();
            if (request.type == OrderType::Limit && level->first < request.price) {
                break;
            }

            auto& maker = level->second.front();
            const auto quantity = remaining < maker.quantity ? remaining : maker.quantity;
            on_trade(Trade{maker.id, request.order_id, level->first, quantity});
            remaining -= quantity;
            maker.quantity -= quantity;

            if (maker.quantity == 0) {
                order_locations_.erase(maker.id);
                level->second.pop_front();
                if (level->second.empty()) {
                    bids_.erase(level);
                }
            }
        }
    }

    if (request.type != OrderType::Limit || remaining == 0) {
        return;
    }

    if (request.side == Side::Buy) {
        auto [level, inserted] = bids_.try_emplace(request.price);
        (void)inserted;
        level->second.push_back(Order{request.order_id, remaining});
        OrderLocation location{Side::Buy, request.price, {}, std::prev(level->second.end())};
        order_locations_.emplace(request.order_id, std::move(location));
    } else {
        auto [level, inserted] = asks_.try_emplace(request.price);
        (void)inserted;
        level->second.push_back(Order{request.order_id, remaining});
        OrderLocation location{Side::Sell, request.price, std::prev(level->second.end()), {}};
        order_locations_.emplace(request.order_id, std::move(location));
    }
}

} // namespace matching_engine
