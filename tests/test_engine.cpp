#include "tickcore/order_book.hpp"
#include "tickcore/risk_gate.hpp"
#include "tickcore/spsc_queue.hpp"

#include <cstdlib>
#include <iostream>

#define CHECK(cond)                                                                           \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            std::cerr << "CHECK FAILED at line " << __LINE__ << ": " << #cond << "\n";        \
            std::exit(1);                                                                     \
        }                                                                                     \
    } while (0)

int main() {
    // 1. SPSC Ring Buffer
    tickcore::SpscQueue<std::uint64_t, 8> q;
    CHECK(q.try_push(101));
    CHECK(q.try_push(202));
    std::uint64_t out = 0;
    CHECK(q.try_pop(out) && out == 101);
    CHECK(q.try_pop(out) && out == 202);
    CHECK(!q.try_pop(out));

    // 2. Pre-Trade Risk Gate
    tickcore::PreTradeRiskGate risk(tickcore::RiskConfig{1000, 10'000'000, 100});
    CHECK(risk.check(10050, 100, 10000) == tickcore::RiskReject::None);
    CHECK(risk.check(10500, 100, 10000) == tickcore::RiskReject::PriceCollarBreached);
    CHECK(risk.check(10000, 2000, 10000) == tickcore::RiskReject::MaxQtyExceeded);
    risk.trigger_kill_switch();
    CHECK(risk.check(10000, 10, 10000) == tickcore::RiskReject::KillSwitchActive);

    // 3. Zero-Allocation Limit Order Book matching + O(1) cancel
    tickcore::LimitOrderBook book(1024, 9000, 11000);
    CHECK(book.add_order(1, tickcore::Side::Sell, 10010, 50) == 0);
    CHECK(book.add_order(2, tickcore::Side::Sell, 10020, 50) == 0);
    CHECK(book.best_ask() == 10010);

    // Crossing buy sweeps 10010 completely and leaves 20 resting at 10015
    CHECK(book.add_order(3, tickcore::Side::Buy, 10015, 70) == 50);
    CHECK(book.best_bid() == 10015);
    CHECK(book.best_ask() == 10020);

    CHECK(book.cancel_order(3));
    CHECK(book.best_bid() == 0);
    CHECK(book.order_count() == 1);

    // Duplicate live IDs and bad prices are rejected
    CHECK(book.add_order(2, tickcore::Side::Sell, 10030, 5) == 0);
    CHECK(book.order_count() == 1);
    tickcore::PreTradeRiskGate gate{tickcore::RiskConfig{}};
    CHECK(gate.check(-1, 10, 0) == tickcore::RiskReject::InvalidPrice);
    CHECK(gate.check(1LL << 62, 4, 0) == tickcore::RiskReject::MaxNotionalExceeded);

    std::cout << "All tickcore tests passed.\n";
    return 0;
}