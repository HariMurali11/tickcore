#pragma once

#include "arena.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace tickcore {

enum class Side : std::uint8_t { Buy = 0, Sell = 1 };

struct Order {
    std::uint64_t id{0};
    std::int64_t price{0};
    std::uint32_t qty{0};
    Side side{Side::Buy};
    Order* prev{nullptr};
    Order* next{nullptr};
};

struct PriceLevel {
    Order* head{nullptr};
    Order* tail{nullptr};
    std::uint64_t total_qty{0};

    void push_back(Order* o) noexcept {
        o->prev = tail;
        o->next = nullptr;
        if (tail) {
            tail->next = o;
        } else {
            head = o;
        }
        tail = o;
        total_qty += o->qty;
    }

    void remove(Order* o) noexcept {
        if (o->prev) {
            o->prev->next = o->next;
        } else {
            head = o->next;
        }
        if (o->next) {
            o->next->prev = o->prev;
        } else {
            tail = o->prev;
        }
        o->prev = nullptr;
        o->next = nullptr;
        total_qty -= o->qty;
    }

    bool empty() const noexcept { return head == nullptr; }
};

class LimitOrderBook {
public:
    LimitOrderBook(
        std::size_t max_orders = 250'000,
        std::int64_t min_price = 0,
        std::int64_t max_price = 50'000)
        : min_price_(min_price),
          max_price_(max_price),
          num_ticks_(static_cast<std::size_t>(max_price - min_price + 1)),
          pool_(max_orders),
          id_index_(max_orders + 1, nullptr),
          bids_(num_ticks_),
          asks_(num_ticks_),
          best_bid_idx_(kInvalidIdx),
          best_ask_idx_(kInvalidIdx) {}

    std::uint32_t add_order(std::uint64_t id, Side side, std::int64_t price, std::uint32_t qty) noexcept {
        if (price < min_price_ || price > max_price_ || id >= id_index_.size() || id_index_[id] != nullptr || qty == 0) {
            return 0;
        }
        const std::size_t tick = to_tick(price);
        const std::uint32_t filled = match(side, tick, qty);
        const std::uint32_t remaining = qty - filled;
        if (remaining == 0) {
            return filled;
        }

        Order* o = pool_.allocate();
        if (!o) {
            return filled;
        }
        o->id = id;
        o->side = side;
        o->price = price;
        o->qty = remaining;

        if (side == Side::Buy) {
            bids_[tick].push_back(o);
            if (best_bid_idx_ == kInvalidIdx || tick > best_bid_idx_) {
                best_bid_idx_ = tick;
            }
        } else {
            asks_[tick].push_back(o);
            if (best_ask_idx_ == kInvalidIdx || tick < best_ask_idx_) {
                best_ask_idx_ = tick;
            }
        }
        id_index_[id] = o;
        ++active_orders_;
        return filled;
    }

    bool cancel_order(std::uint64_t id) noexcept {
        if (id >= id_index_.size() || id_index_[id] == nullptr) {
            return false;
        }
        Order* o = id_index_[id];
        const std::size_t tick = to_tick(o->price);
        if (o->side == Side::Buy) {
            bids_[tick].remove(o);
            if (tick == best_bid_idx_ && bids_[tick].empty()) {
                advance_best_bid();
            }
        } else {
            asks_[tick].remove(o);
            if (tick == best_ask_idx_ && asks_[tick].empty()) {
                advance_best_ask();
            }
        }
        id_index_[id] = nullptr;
        pool_.deallocate(o);
        --active_orders_;
        return true;
    }

    std::int64_t best_bid() const noexcept {
        return best_bid_idx_ == kInvalidIdx ? 0 : min_price_ + static_cast<std::int64_t>(best_bid_idx_);
    }

    std::int64_t best_ask() const noexcept {
        return best_ask_idx_ == kInvalidIdx ? 0 : min_price_ + static_cast<std::int64_t>(best_ask_idx_);
    }

    std::size_t order_count() const noexcept { return active_orders_; }

private:
    static constexpr std::size_t kInvalidIdx = std::numeric_limits<std::size_t>::max();

    std::size_t to_tick(std::int64_t price) const noexcept {
        return static_cast<std::size_t>(price - min_price_);
    }

    void advance_best_bid() noexcept {
        while (best_bid_idx_ != kInvalidIdx && bids_[best_bid_idx_].empty()) {
            if (best_bid_idx_ == 0) {
                best_bid_idx_ = kInvalidIdx;
                return;
            }
            --best_bid_idx_;
        }
    }

    void advance_best_ask() noexcept {
        while (best_ask_idx_ < num_ticks_ && asks_[best_ask_idx_].empty()) {
            ++best_ask_idx_;
        }
        if (best_ask_idx_ >= num_ticks_) {
            best_ask_idx_ = kInvalidIdx;
        }
    }

    std::uint32_t match(Side side, std::size_t limit_tick, std::uint32_t qty) noexcept {
        std::uint32_t filled = 0;
        if (side == Side::Buy) {
            while (filled < qty && best_ask_idx_ != kInvalidIdx && best_ask_idx_ <= limit_tick) {
                filled += match_level(asks_[best_ask_idx_], qty - filled);
                if (asks_[best_ask_idx_].empty()) {
                    advance_best_ask();
                }
            }
        } else {
            while (filled < qty && best_bid_idx_ != kInvalidIdx && best_bid_idx_ >= limit_tick) {
                filled += match_level(bids_[best_bid_idx_], qty - filled);
                if (bids_[best_bid_idx_].empty()) {
                    advance_best_bid();
                }
            }
        }
        return filled;
    }

    std::uint32_t match_level(PriceLevel& lvl, std::uint32_t need) noexcept {
        std::uint32_t taken = 0;
        while (taken < need && lvl.head) {
            Order* resting = lvl.head;
            const std::uint32_t trade = std::min(need - taken, resting->qty);
            resting->qty -= trade;
            lvl.total_qty -= trade;
            taken += trade;
            if (resting->qty == 0) {
                lvl.remove(resting);
                id_index_[resting->id] = nullptr;
                pool_.deallocate(resting);
                --active_orders_;
            }
        }
        return taken;
    }

    std::int64_t min_price_;
    std::int64_t max_price_;
    std::size_t num_ticks_;
    ObjectPool<Order> pool_;
    std::vector<Order*> id_index_;
    std::vector<PriceLevel> bids_;
    std::vector<PriceLevel> asks_;
    std::size_t best_bid_idx_;
    std::size_t best_ask_idx_;
    std::size_t active_orders_{0};
};

} // namespace tickcore