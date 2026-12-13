# tickcore

A single-writer C++20 limit order book, lock-free SPSC ring buffer, and inline pre-trade risk gate designed for predictable tail latency.

## Architecture

- **Zero-Allocation Hot Path**: Orders live in a pre-allocated O(1) `ObjectPool`, price levels are stored in a flat tick-indexed array, and order IDs map through a flat pointer table. No `new`, `delete`, `std::map`, or `std::unordered_map` allocations occur after startup.
- **Lock-Free SPSC Queue (`spsc_queue.hpp`)**: Power-of-two ring buffer with `alignas(64)` cache-line padding on `head_` and `tail_` to prevent false sharing, using `memory_order_acquire`/`release`.
- **Inline Pre-Trade Risk (`risk_gate.hpp`)**: Checks max order qty, notional cap, fat-finger price collar, and an atomic kill switch before touching the book.
- **Tail-Latency Harness (`bench_main.cpp`)**: Records per-event nanosecond timings across 100,000 orders and prints `p50`, `p99`, `p99.9`, and `max`.

## Design Trade-offs & Known Limitations

- **Bounded price range**: Using a flat tick-indexed array gives O(1) price-level lookup and eliminates red-black tree pointer chasing, but assumes prices stay within a configured `[min_price, max_price]` window and scans linearly across empty ticks when the top of book is swept.
- **Dense order IDs**: The flat `id_index_` table assumes monotonically increasing internal order IDs. Supporting arbitrary 64-bit exchange IDs would require a fixed-capacity open-addressing hash table.
- **Clock overhead**: `std::chrono::steady_clock` adds ~15-25 ns of measurement overhead per event on Linux VDSO; production profiling would use `rdtsc` with CPU pinning and isolated cores.

## Build & Run

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel
    ctest --test-dir build --output-on-failure
    ./build/tickcore_bench