#include "tickcore/order_book.hpp"
#include "tickcore/risk_gate.hpp"
#include "tickcore/spsc_queue.hpp"

#include <cassert>
#include <iostream>

int main() {
    // 1. SPSC Ring Buffer
    tickcore::SpscQueue<std::uint64_t, 8> q;
    assert(q.try_push(101));
    assert(q.try_push(202));
    std::uint64_t out = 0;
    assert(q.try_pop(out) && out == 101);
    assert(q.try_pop(out) && out == 202);
    assert(!q.try_pop(out));

    // 2. Pre-Trade Risk Gate
    tickcore::PreTradeRiskGate risk(tickcore::RiskConfig{1000, 10'000'000, 100});
    assert(risk.check(10050, 100, 10000) == tickcore::RiskReject::None);
    assert(risk.check(10500, 100, 10000) == tickcore::RiskReject::PriceCollarBreached);
    assert(risk.check(10000, 2000, 10000) == tickcore::RiskReject::MaxQtyExceeded);
    risk.trigger_kill_switch();
    assert(risk.check(10000, 10, 10000) == tickcore::RiskReject::KillSwitchActive);

    // 3. Limit Order Book matching + O(1) cancel
    tickcore::LimitOrderBook book(1024);
    assert(book.add_order(1, tickcore::Side::Sell, 10010, 50) == 0);
    assert(book.add_order(2, tickcore::Side::Sell, 10020, 50) == 0);
    assert(book.best_ask() == 10010);

    // Crossing buy sweeps 10010 completely and leaves 20 resting at 10015
    assert(book.add_order(3, tickcore::Side::Buy, 10015, 70) == 50);
    assert(book.best_bid() == 10015);
    assert(book.best_ask() == 10020);

    assert(book.cancel_order(3));
    assert(book.best_bid() == 0);
    assert(book.order_count() == 1);

    std::cout << "All tickcore tests passed.\n";
    return 0;
}