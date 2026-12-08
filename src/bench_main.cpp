#include "tickcore/order_book.hpp"
#include "tickcore/risk_gate.hpp"
#include "tickcore/spsc_queue.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

int main() {
    constexpr std::size_t kEvents = 100'000;
    tickcore::LimitOrderBook book(kEvents + 10'000);
    tickcore::PreTradeRiskGate risk(tickcore::RiskConfig{});

    std::mt19937_64 rng(42);
    std::uniform_int_distribution<std::int64_t> price_dist(9950, 10050);
    std::uniform_int_distribution<std::uint32_t> qty_dist(1, 500);

    std::vector<std::int64_t> latencies_ns;
    latencies_ns.reserve(kEvents);

    for (std::uint64_t i = 1; i <= kEvents; ++i) {
        const auto side = (i & 1) ? tickcore::Side::Buy : tickcore::Side::Sell;
        const auto price = price_dist(rng);
        const auto qty = qty_dist(rng);

        const auto t0 = std::chrono::steady_clock::now();
        if (risk.check(price, qty, 10000) == tickcore::RiskReject::None) {
            book.add_order(i, side, price, qty);
        }
        const auto t1 = std::chrono::steady_clock::now();
        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    }

    std::sort(latencies_ns.begin(), latencies_ns.end());
    auto pct = [&](double p) {
        return latencies_ns[static_cast<std::size_t>(p * static_cast<double>(latencies_ns.size() - 1))];
    };

    std::cout << "Events: " << kEvents << " | Resting: " << book.order_count() << "\n"
              << "p50:   " << pct(0.50) << " ns\n"
              << "p99:   " << pct(0.99) << " ns\n"
              << "p99.9: " << pct(0.999) << " ns\n"
              << "max:   " << latencies_ns.back() << " ns\n";
    return 0;
}