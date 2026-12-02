# High-Frequency Order Matching Engine

A C++20 price-time-priority order book for limit, market, and cancel requests, with a bounded single-producer/single-consumer ring buffer for low-contention handoff.

## Features

- Best-price, then FIFO matching for each price level.
- Partial fills and limit-order remainders.
- Market orders consume available liquidity without resting.
- Cancellation by order ID using a hash-map index.
- SPSC queue with acquire/release atomics and explicit full/empty backpressure.
- Deterministic order-book processing; the queue is a separate producer/consumer building block.

Price levels are ordered maps, so finding the best price and creating/removing a level are `O(log P)`, where `P` is the number of price levels. Looking up an order ID and removing it from its FIFO level are average `O(1)`; a request that matches multiple resting orders takes time proportional to the number of fills.

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Run the standalone microbenchmark with:

```sh
./build/matching_engine_benchmark
```

It reports per-request latency percentiles for one resting limit order and one immediately matching market order per iteration. Results depend on compiler, build mode, and hardware; the benchmark does not guarantee a particular latency.

`SpscRingBuffer<T, Capacity>` requires exactly one producer and one consumer. It is a non-blocking, bounded queue; `try_push` and `try_pop` return `false` when full or empty.
