#include "book/book.h"

namespace tickpath::book {

namespace {
std::optional<Level> find_best(const std::array<Level, kMaxLevels>& book) {
    for (const auto& lv : book) {
        if (lv.occupied) return lv;
    }
    return std::nullopt;
}
}

bool OrderBook::apply(const wire::MarketUpdate& update) {
    if (update.level >= kMaxLevels) return false;

    auto& bk = (update.side == wire::Side::Bid) ? m_bids : m_asks;
    auto& x = bk[update.level];

    if (update.quantity == 0) {
        x = Level{};
    } else {
        x.price_ticks = update.price_ticks;
        x.quantity = update.quantity;
        x.occupied = true;
    }

    if (update.side == wire::Side::Bid) {
        b_bid = find_best(m_bids);
    } else {
        b_ask = find_best(m_asks);
    }
    return true;
}

std::uint32_t OrderBook::total_quantity(wire::Side side) const {
    std::uint32_t q = 0;
    const auto& bk = (side == wire::Side::Bid) ? m_bids : m_asks;
    for (const auto& lv : bk) q += lv.occupied ? lv.quantity : 0;
    return q;
}

const Level& OrderBook::level_at(wire::Side side, std::uint8_t level) const {
    static const Level kEmpty{};
    if (level >= kMaxLevels) return kEmpty;
    const auto& bk = (side == wire::Side::Bid) ? m_bids : m_asks;
    return bk[level];
}

}  // namespace tickpath::book
