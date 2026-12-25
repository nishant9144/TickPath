// Benchmark: per-packet latency through one shard, then throughput across
// 1..N OpenMP shards.
//
//   - packets are generated before any timing
//   - each run is preceded by a warm-up pass
//   - results feed a volatile sink so the work cannot be optimised away
//   - the clock's own overhead is measured and printed
//   - packets are partitioned per shard before the timer starts, so throughput
//     measures processing only, not routing

#include "wire/wire.h"
#include "engine/engine.h"
#include "bench/latency_stats.h"

#include <omp.h>
#include <chrono>
#include <cstdio>
#include <vector>
#include <random>

using namespace tickpath;
using clock_type = std::chrono::steady_clock;

namespace {

volatile std::uint64_t g_sink = 0;
inline std::uint64_t digest(const engine::ProcessResult& r) {
    return static_cast<std::uint64_t>(r.outcome) + (r.order ? r.order->quantity : 0);
}

// Accumulates locally and publishes once, so shards do not contend on (or race
// for) a shared counter while the timer is running.
std::uint64_t run_lane(engine::ShardEngine& e, const std::vector<std::uint64_t>& lane) {
    std::uint64_t sum = 0;
    for (auto p : lane) sum += digest(e.process(p));
    return sum;
}

constexpr std::uint32_t kSymbols = 1024;
constexpr std::size_t   kEvents  = 1'000'000;

std::vector<std::uint64_t> make_packets(std::size_t n) {
    std::vector<std::uint64_t> pkts;
    pkts.reserve(n);
    std::mt19937 rng(12345);
    std::uniform_int_distribution<std::uint32_t> sym(0, kSymbols - 1);
    std::uniform_int_distribution<int> side(0, 1);
    std::uniform_int_distribution<int> lvl(0, 15);
    std::uniform_int_distribution<int> px(1, 255);
    std::uniform_int_distribution<int> qty(0, 255);  // spans remove/signal/risk

    for (std::size_t i = 0; i < n; ++i) {
        wire::MarketUpdate u{};
        u.symbol      = sym(rng);
        u.side        = side(rng) ? wire::Side::Ask : wire::Side::Bid;
        u.level       = static_cast<std::uint8_t>(lvl(rng));
        u.price_ticks = px(rng);
        u.quantity    = static_cast<std::uint32_t>(qty(rng));
        pkts.push_back(wire::encode(u));
    }
    return pkts;
}

double clock_overhead_p50() {
    std::vector<double> s;
    s.reserve(100000);
    for (int i = 0; i < 100000; ++i) {
        auto t0 = clock_type::now();
        auto t1 = clock_type::now();
        s.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    auto st = bench::compute(std::move(s));
    bench::print("clock-overhead", st);
    return st.p50;
}

// --- A) latency through one shard (all symbols in it) ------------------------
void run_latency(const std::vector<std::uint64_t>& pkts) {
    engine::ShardEngine e(kSymbols, /*shard*/ 0, /*num_shards*/ 1);

    g_sink = g_sink + run_lane(e, pkts);   // warm-up

    std::uint64_t sum = 0;
    std::vector<double> samples;
    samples.reserve(pkts.size());
    for (auto p : pkts) {
        auto t0 = clock_type::now();
        auto r  = e.process(p);
        auto t1 = clock_type::now();
        sum += digest(r);
        samples.push_back(
            std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    g_sink = g_sink + sum;
    bench::print("process()", bench::compute(std::move(samples)));
}

// --- B) throughput scaling across shards -------------------------------------
void run_throughput(const std::vector<std::uint64_t>& pkts, int max_shards) {
    std::printf("\nthroughput scaling (events/sec, %zu events, %u symbols):\n",
                pkts.size(), kSymbols);
    double base_meps = 0.0;

    for (int S = 1; S <= max_shards; S *= 2) {
        // Pre-partition per shard (setup, untimed).
        std::vector<std::vector<std::uint64_t>> lanes(S);
        for (auto& l : lanes) l.reserve(pkts.size() / S + 16);
        for (auto p : pkts) {
            auto d = wire::decode(p);
            if (d) lanes[d->symbol % S].push_back(p);
        }

        std::vector<engine::ShardEngine> shards;
        shards.reserve(S);
        for (int s = 0; s < S; ++s) shards.emplace_back(kSymbols, s, S);

        std::uint64_t sum = 0;
        // warm-up (parallel, untimed)
        #pragma omp parallel for num_threads(S) reduction(+:sum)
        for (int s = 0; s < S; ++s) sum += run_lane(shards[s], lanes[s]);

        const double t0 = omp_get_wtime();
        #pragma omp parallel for num_threads(S) reduction(+:sum)
        for (int s = 0; s < S; ++s) sum += run_lane(shards[s], lanes[s]);
        const double t1 = omp_get_wtime();
        g_sink = g_sink + sum;

        const double secs = t1 - t0;
        const double meps = (secs > 0) ? (pkts.size() / secs) / 1e6 : 0.0;
        if (S == 1) base_meps = meps;
        std::printf("  shards=%2d  %8.2f M events/s  %6.1f ns/event   speedup vs 1: %.2fx\n",
                    S, meps, meps > 0 ? 1e3 / meps : 0.0, base_meps > 0 ? meps / base_meps : 0.0);
    }
}

}  // namespace

int main() {
    std::printf("TickPath benchmark (bit-stuffed wire, %u symbols)\n",
                kSymbols);
    std::printf("hardware threads available to OpenMP: %d\n\n",
                omp_get_max_threads());

    auto pkts = make_packets(kEvents);

    double floor_ns = clock_overhead_p50();
    std::printf("--> latency numbers include clock overhead, p50 = %.1f ns\n\n",
                floor_ns);

    run_latency(pkts);

    int maxs = omp_get_max_threads();
    if (maxs > 16) maxs = 16;
    run_throughput(pkts, maxs);

    std::printf("\n(sink=%llu)\n", (unsigned long long)g_sink);
    return 0;
}
