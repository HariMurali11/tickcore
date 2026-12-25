#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>

namespace tickcore {

struct RiskConfig {
    std::uint32_t max_order_qty = 10'000;
    std::int64_t max_notional = 50'000'000; // in price ticks * qty
    std::int64_t max_collar_ticks = 500;    // fat-finger distance from reference price
};

enum class RiskReject : std::uint8_t {
    None = 0,
    KillSwitchActive,
    MaxQtyExceeded,
    MaxNotionalExceeded,
    PriceCollarBreached,
    InvalidPrice
};

class PreTradeRiskGate {
public:
    explicit PreTradeRiskGate(RiskConfig cfg) : cfg_(cfg) {}

    void trigger_kill_switch() noexcept { killed_.store(true, std::memory_order_release); }
    void reset_kill_switch() noexcept { killed_.store(false, std::memory_order_release); }

    RiskReject check(std::int64_t price, std::uint32_t qty, std::int64_t ref_price) const noexcept {
        if (killed_.load(std::memory_order_acquire)) return RiskReject::KillSwitchActive;
        if (qty == 0 || qty > cfg_.max_order_qty) return RiskReject::MaxQtyExceeded;
        if (price <= 0) return RiskReject::InvalidPrice;
        // Divide instead of multiplying so a huge price cannot overflow.
        if (price > cfg_.max_notional / static_cast<std::int64_t>(qty)) {
            return RiskReject::MaxNotionalExceeded;
        }
        if (ref_price > 0 && std::abs(price - ref_price) > cfg_.max_collar_ticks) {
            return RiskReject::PriceCollarBreached;
        }
        return RiskReject::None;
    }

private:
    RiskConfig cfg_;
    alignas(64) std::atomic<bool> killed_{false};
};

} // namespace tickcore