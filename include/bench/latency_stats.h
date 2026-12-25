#pragma once

// Percentiles over per-event latency samples.

#include <cstdint>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cmath>

namespace tickpath::bench {

    struct LatencyStats {
        std::uint64_t count = 0;
        double p50  = 0, p95 = 0, p99 = 0, p999 = 0;
        double min  = 0, max = 0, mean = 0;
    };

// Compute stats from raw samples (in nanoseconds). Sorts a copy.
// Percentile convention: nearest-rank on the sorted array.
    inline LatencyStats compute(std::vector<double> samples) {
        LatencyStats s;
        if (samples.empty()) return s;
        std::sort(samples.begin(), samples.end());
        s.count = samples.size();

        auto pct = [&](double p) {
            // nearest-rank: index = ceil(p/100 * N) - 1, clamped
            std::size_t idx = static_cast<std::size_t>(std::ceil(p / 100.0 * s.count));
            if (idx > 0) --idx;
            if (idx >= s.count) idx = s.count - 1;
            return samples[idx];
        };

        s.min  = samples.front();
        s.max  = samples.back();
        s.p50  = pct(50.0);
        s.p95  = pct(95.0);
        s.p99  = pct(99.0);
        s.p999 = pct(99.9);

        double sum = 0;
        for (double v : samples) sum += v;
        s.mean = sum / s.count;
        return s;
    }

    inline void print(const char* label, const LatencyStats& s) {
        std::printf("%-14s  n=%llu  p50=%.1f  p95=%.1f  p99=%.1f  p99.9=%.1f  "
                    "min=%.1f  max=%.1f  mean=%.1f  (ns)\n",
                    label,
                    static_cast<unsigned long long>(s.count),
                    s.p50, s.p95, s.p99, s.p999, s.min, s.max, s.mean);
    }

}  // namespace tickpath::bench
