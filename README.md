# TickPath

A multi-symbol market-data engine in C++20. It decodes bit-stuffed 64-bit packets, updates a per-symbol order book, and runs a simple signal and risk check on every update.

Work is split between symbols, never within a packet. Each shard owns the symbols where `symbol % num_shards == shard_id` and runs single-threaded on its own books. Shards share no state, so the packet path has no locks or atomics.

```
packet -> decode + validate -> order book -> signal -> risk check -> outcome
```

## Wire format

One packet is one `uint64`. The 49-bit payload is written least significant bit first, with a 0 inserted after every five consecutive 1s, then padded with zeros to 64 bits.

| Bits | Field |
|---|---|
| 0-27 | symbol |
| 28-31 | level |
| 32 | side (0 = bid, 1 = ask) |
| 33-40 | quantity (0 removes the level) |
| 41-48 | price in ticks |

`decode` unstuffs the packet, stuffs it again and compares the result with the original. Bad stuffing or dirty padding fails that check and is rejected.

## Design

- **Order book:** 16 fixed levels per side, stored in arrays. The best bid and ask are recomputed on write, so reads are free.
- **Memory:** every book is allocated when the shard is created. Nothing is allocated on the packet path.
- **Signal:** compares the quantity at the best bid and best ask. An imbalance of 50 or more produces an order, and the risk check rejects orders above 200.

## Build and run

Needs CMake 3.16+, a C++20 compiler and OpenMP. On macOS: `brew install libomp`.

```
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/bench_latency
```

## Benchmark

1M random packets over 1,024 symbols, on a 2-vCPU cloud VM (Intel Xeon 2.30 GHz, GCC 13.3, Release build). Typical of five runs:

| Measurement | Result |
|---|---|
| Latency per packet, p50 | 321 ns, including about 22 ns of clock overhead |
| Latency per packet, p99 | 391-440 ns |
| Throughput, 1 shard | 3.4 M packets/s |
| Throughput, 2 shards | 5.1-6.9 M packets/s |

Things to know when reading these numbers:

- Packets are generated, warmed up and partitioned by shard before the timer starts. The results measure processing, not routing.
- Results depend heavily on the machine. On Apple silicon the clock ticks about every 42 ns, so single-packet latencies come out in steps of that size. The `ns/event` figure in the throughput table is more precise there.

## Limits

- Symbols must be dense, from 0 to `total_symbols - 1`.
- The best price is the lowest occupied level. The book trusts the feed's level numbers and does not sort by price.
- There is no networking or packet routing between shards.

## Related

The bit-unstuffing routine comes from my earlier [Order-book](https://github.com/nishant9144/Order-book) project.
