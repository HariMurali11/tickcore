#pragma once

#include "arena.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <unordered_map>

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
        if (tail) tail->next = o;
        else head = o;
        tail = o;
        total_qty += o->qty;
    }

    void remove(Order* o) noexcept {
        if (o->prev) o->prev->next = o->next;
        else head = o->next;
        if (o->next) o->next->prev = o->prev;
        else tail = o->prev;
        total_qty -= o->qty;
    }

    bool empty() const noexcept { return head == nullptr; }
};

class LimitOrderBook {
public:
    explicit LimitOrderBook(std::size_t max_orders = 250'000) : pool_(max_orders) {
        index_.reserve(max_orders);
    }

    std::uint32_t add_order(std::uint64_t id, Side side, std::int64_t price, std::uint32_t qty) {
        std::uint32_t filled = match(side, price, qty);
        std::uint32_t remaining = qty - filled;
        if (remaining == 0) return filled;

        Order* o = pool_.allocate();
        if (!o) return filled;
        o->id = id;
        o->side = side;
        o->price = price;
        o->qty = remaining;

        if (side == Side::Buy) bids_[price].push_back(o);
        else asks_[price].push_back(o);
        index_[id] = o;
        return filled;
    }

    bool cancel_order(std::uint64_t id) {
        auto it = index_.find(id);
        if (it == index_.end()) return false;
        Order* o = it->second;
        if (o->side == Side::Buy) {
            auto lvl = bids_.find(o->price);
            lvl->second.remove(o);
            if (lvl->second.empty()) bids_.erase(lvl);
        } else {
            auto lvl = asks_.find(o->price);
            lvl->second.remove(o);
            if (lvl->second.empty()) asks_.erase(lvl);
        }
        index_.erase(it);
        pool_.deallocate(o);
        return true;
    }

    std::int64_t best_bid() const noexcept { return bids_.empty() ? 0 : bids_.begin()->first; }
    std::int64_t best_ask() const noexcept { return asks_.empty() ? 0 : asks_.begin()->first; }
    std::size_t order_count() const noexcept { return index_.size(); }

private:
    std::uint32_t match(Side side, std::int64_t price, std::uint32_t qty) {
        std::uint32_t filled = 0;
        if (side == Side::Buy) {
            while (filled < qty && !asks_.empty() && asks_.begin()->first <= price) {
                filled += match_level(asks_, asks_.begin(), qty - filled);
            }
        } else {
            while (filled < qty && !bids_.empty() && bids_.begin()->first >= price) {
                filled += match_level(bids_, bids_.begin(), qty - filled);
            }
        }
        return filled;
    }

    template <typename BookMap>
    std::uint32_t match_level(BookMap& book, typename BookMap::iterator lvl_it, std::uint32_t need) {
        std::uint32_t taken = 0;
        PriceLevel& lvl = lvl_it->second;
        while (taken < need && lvl.head) {
            Order* resting = lvl.head;
            std::uint32_t trade = std::min(need - taken, resting->qty);
            resting->qty -= trade;
            lvl.total_qty -= trade;
            taken += trade;
            if (resting->qty == 0) {
                lvl.remove(resting);
                index_.erase(resting->id);
                pool_.deallocate(resting);
            }
        }
        if (lvl.empty()) book.erase(lvl_it);
        return taken;
    }

    ObjectPool<Order> pool_;
    std::unordered_map<std::uint64_t, Order*> index_;
    std::map<std::int64_t, PriceLevel, std::greater<std::int64_t>> bids_;
    std::map<std::int64_t, PriceLevel, std::less<std::int64_t>> asks_;
};

} // namespace tickcore