#pragma once
// Fixed-depth L2 book. The best bid and ask are recomputed on write, so reads
// are free. Level 0 is the top of book: best = lowest occupied level.
#include "wire/wire.h"
#include <cstdint>
#include <array>
#include <optional>

namespace tickpath::book {

inline constexpr std::size_t kMaxLevels = 16;

struct Level {
    std::int32_t  price_ticks = 0;
    std::uint32_t quantity    = 0;
    bool          occupied    = false;
};

class OrderBook {
public:
    OrderBook() = default;
    bool apply(const wire::MarketUpdate& update);
    std::optional<Level> best_bid() const { return b_bid; }
    std::optional<Level> best_ask() const { return b_ask; }
    std::uint32_t total_quantity(wire::Side side) const;
    const Level& level_at(wire::Side side, std::uint8_t level) const;
private:
    std::array<Level, kMaxLevels> m_bids{};
    std::array<Level, kMaxLevels> m_asks{};
    std::optional<Level> b_bid{};
    std::optional<Level> b_ask{};
};

}  // namespace tickpath::book
