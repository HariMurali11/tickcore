# tickcore

A deterministic, zero-allocation C++20 limit order book, lock-free SPSC ring buffer, and inline pre-trade risk engine built for tail-latency predictability.

## Architecture

- **Lock-Free SPSC Ring Buffer**: Power-of-two ring buffer using acquire/release atomics and 64-byte cache-line padding to eliminate false sharing.
- **Zero-Allocation Hot Path**: Pre-allocated O(1) slab pool removes malloc/free jitter from order entry and matching.
- **Single-Writer Limit Order Book**: Price-time priority (FIFO) matching with intrusive doubly-linked lists for O(1) order cancellation.
- **Inline Pre-Trade Risk Gate**: Sub-nanosecond checks for max order quantity, notional limits, fat-finger price collars, and an atomic global kill switch.
- **Tail-Latency Harness**: Captures per-event nanosecond timings and reports p50, p99, p99.9, and max.

## Build & Run

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel
    ctest --test-dir build --output-on-failure
    ./build/tickcore_bench
