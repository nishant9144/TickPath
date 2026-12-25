#include "engine/engine.h"

namespace tickpath::engine {

ShardEngine::ShardEngine(std::uint32_t total_symbols,
                         std::uint32_t shard_id,
                         std::uint32_t num_shards)
    : shard_id_(shard_id), num_shards_(num_shards) {
    // Symbols owned: shard_id, shard_id+num_shards, ... -> ceil division.
    const std::uint32_t owned =
        (total_symbols > shard_id)
            ? (total_symbols - shard_id + num_shards - 1) / num_shards
            : 0;
    books_.resize(owned);   // the ONLY allocation, at init
}

const book::OrderBook& ShardEngine::book_for(std::uint32_t symbol) const {
    return books_[symbol / num_shards_];
}

std::optional<Order> ShardEngine::run_strategy(const book::OrderBook& bk) const {
    const auto b = bk.best_bid();
    const auto a = bk.best_ask();
    if (!b || !a) return std::nullopt;

    const std::int64_t bid_qty = static_cast<std::int64_t>(b->quantity);
    const std::int64_t ask_qty = static_cast<std::int64_t>(a->quantity);
    const std::int64_t imbalance = bid_qty - ask_qty;
    const std::uint32_t mag =
        static_cast<std::uint32_t>(imbalance >= 0 ? imbalance : -imbalance);

    if (mag < kSignalMargin) return std::nullopt;

    Order ord{};
    if (imbalance > 0) {
        ord.side = wire::Side::Bid;
        ord.price_ticks = a->price_ticks;
    } else {
        ord.side = wire::Side::Ask;
        ord.price_ticks = b->price_ticks;
    }
    ord.quantity = mag;
    return ord;
}

bool ShardEngine::passes_risk(const Order& o) const {
    return o.quantity <= kMaxOrderSize;
}

ProcessResult ShardEngine::process(std::uint64_t packet) {
    const auto decoded = wire::decode(packet);
    if (!decoded) return {Outcome::InvalidFrame, std::nullopt, 0};

    const std::uint32_t sym = decoded->symbol;
    if (sym % num_shards_ != shard_id_) {
        return {Outcome::NotMyShard, std::nullopt, sym};
    }

    const std::uint32_t idx = sym / num_shards_;
    if (idx >= books_.size()) return {Outcome::InvalidFrame, std::nullopt, sym};

    books_[idx].apply(*decoded);

    const auto intent = run_strategy(books_[idx]);
    if (!intent) return {Outcome::NoSignal, std::nullopt, sym};
    if (!passes_risk(*intent)) return {Outcome::RiskReject, std::nullopt, sym};

    const Outcome oc =
        (intent->side == wire::Side::Bid) ? Outcome::Buy : Outcome::Sell;
    return {oc, intent, sym};
}

}  // namespace tickpath::engine
