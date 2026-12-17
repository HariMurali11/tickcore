#include "tickcore/itch50.hpp"
#include "tickcore/order_book.hpp"
#include "tickcore/risk_gate.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>

static std::vector<std::uint8_t> build_itch_stream(std::size_t count) {
    std::vector<std::uint8_t> buf;
    buf.reserve(count * 36);
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<std::uint32_t> price_dist(9950, 10050);
    std::uniform_int_distribution<std::uint32_t> qty_dist(1, 500);

    for (std::uint64_t i = 1; i <= count; ++i) {
        if (i > 100 && (i % 5 == 0)) {
            std::uint8_t msg[19]{};
            msg[0] = 'D';
            tickcore::write_be64(msg + 11, i - 50);
            buf.insert(buf.end(), msg, msg + 19);
        } else {
            std::uint8_t msg[36]{};
            msg[0] = 'A';
            tickcore::write_be64(msg + 11, i);
            msg[19] = (i & 1) ? 'B' : 'S';
            tickcore::write_be32(msg + 20, qty_dist(rng));
            tickcore::write_be32(msg + 32, price_dist(rng));
            buf.insert(buf.end(), msg, msg + 36);
        }
    }
    return buf;
}

int main() {
    constexpr std::size_t kEvents = 100'000;
    const auto stream = build_itch_stream(kEvents);

    tickcore::LimitOrderBook book(kEvents + 10'000, 9000, 11000);
    tickcore::PreTradeRiskGate risk(tickcore::RiskConfig{});

    std::vector<std::int64_t> latencies_ns;
    latencies_ns.reserve(kEvents);

    std::size_t offset = 0;
    tickcore::ItchEvent ev{};
    while (offset < stream.size()) {
        const auto t0 = std::chrono::steady_clock::now();
        const std::size_t n = tickcore::Itch50Decoder::decode(
            stream.data() + offset, stream.size() - offset, ev);
        if (n == 0) break;
        offset += n;

        if (ev.type == 'A') {
            if (risk.check(ev.price, ev.shares, 10000) == tickcore::RiskReject::None) {
                book.add_order(ev.order_ref, ev.side, ev.price, ev.shares);
            }
        } else if (ev.type == 'D') {
            book.cancel_order(ev.order_ref);
        }
        const auto t1 = std::chrono::steady_clock::now();
        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    }

    std::ofstream csv("latencies.csv");
    csv << "latency_ns\n";
    for (auto ns : latencies_ns) csv << ns << "\n";

    std::sort(latencies_ns.begin(), latencies_ns.end());
    auto pct = [&](double p) {
        return latencies_ns[static_cast<std::size_t>(p * static_cast<double>(latencies_ns.size() - 1))];
    };

    std::cout << "ITCH 5.0 Events: " << latencies_ns.size() << " | Resting: " << book.order_count() << "\n"
              << "p50:   " << pct(0.50) << " ns\n"
              << "p99:   " << pct(0.99) << " ns\n"
              << "p99.9: " << pct(0.999) << " ns\n"
              << "max:   " << latencies_ns.back() << " ns\n";
    return 0;
}