#pragma once

// Multi-symbol sharded engine.
//
// Work is split between symbols, never within a packet. Each shard owns the
// symbols where symbol % num_shards == shard_id and runs a single-threaded
// path (decode -> book -> strategy -> risk) on its own books. Shards share no
// state, so the packet path needs no locks or atomics.
//
// Quantity is 8 bits on the wire, so the largest imbalance is 255. The signal
// margin (50) and order cap (200) are chosen so that every outcome is reachable.

#include "wire/wire.h"
#include "book/book.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace tickpath::engine {

enum class Outcome : std::uint8_t {
    InvalidFrame = 0,
    NoSignal     = 1,
    Buy          = 2,
    Sell         = 3,
    RiskReject   = 4,
    NotMyShard   = 5,   // packet routed to the wrong shard (a bug upstream)
};

struct Order {
    wire::Side    side;
    std::uint8_t  _reserved[3];
    std::int32_t  price_ticks;
    std::uint32_t quantity;
};

inline constexpr std::uint32_t kSignalMargin = 50;
inline constexpr std::uint32_t kMaxOrderSize = 200;

struct ProcessResult {
    Outcome              outcome;
    std::optional<Order> order;    // set iff Buy or Sell
    std::uint32_t        symbol;   // which symbol this packet touched
};

// One shard: owns books for symbols where (symbol % num_shards == shard_id),
// stored densely at index (symbol / num_shards). Symbols are assumed dense
// 0..total_symbols-1 (benchmark convention).
class ShardEngine {
public:
    ShardEngine(std::uint32_t total_symbols,
                std::uint32_t shard_id,
                std::uint32_t num_shards);

    // Hot path: decode -> ownership check -> book apply -> strategy -> risk.
    ProcessResult process(std::uint64_t packet);

    const book::OrderBook& book_for(std::uint32_t symbol) const;
    std::uint32_t shard_id() const { return shard_id_; }

private:
    std::optional<Order> run_strategy(const book::OrderBook& bk) const;
    bool passes_risk(const Order& o) const;

    std::uint32_t shard_id_;
    std::uint32_t num_shards_;
    std::vector<book::OrderBook> books_;   // allocated ONCE at init, never in hot path
};

}  // namespace tickpath::engine
