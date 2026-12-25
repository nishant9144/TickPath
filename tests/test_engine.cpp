#include "engine/engine.h"
#include <gtest/gtest.h>
using namespace tickpath;
using engine::Outcome;
using wire::Side;

static std::uint64_t pkt(std::uint32_t sym, Side s, std::uint8_t lvl,
                         std::int32_t px, std::uint32_t q) {
    return wire::encode({sym, s, lvl, px, q});
}

TEST(Shard, Routing) {
    engine::ShardEngine e0(8, 0, 2), e1(8, 1, 2);
    auto p5 = pkt(5, Side::Bid, 0, 100, 60);
    EXPECT_EQ(e0.process(p5).outcome, Outcome::NotMyShard);  // 5%2=1
    EXPECT_NE(e1.process(p5).outcome, Outcome::NotMyShard);
}

TEST(Shard, SymbolsIsolated) {
    engine::ShardEngine e(8, 0, 1);
    e.process(pkt(2, Side::Bid, 0, 100, 200));
    e.process(pkt(4, Side::Ask, 0, 105, 10));
    // symbol 2 has only a bid; symbol 4 only an ask -> both NoSignal, books separate
    EXPECT_TRUE(e.book_for(2).best_bid().has_value());
    EXPECT_FALSE(e.book_for(2).best_ask().has_value());
    EXPECT_TRUE(e.book_for(4).best_ask().has_value());
}

TEST(Outcomes, AllFiveReachable) {
    engine::ShardEngine e(4, 0, 1);
    // InvalidFrame
    EXPECT_EQ(e.process(~0ULL).outcome, Outcome::InvalidFrame);
    // NoSignal (one-sided)
    EXPECT_EQ(e.process(pkt(1, Side::Bid, 0, 100, 30)).outcome, Outcome::NoSignal);
    // Buy: bid 100 vs ask 30 -> imb 70 (>=50, <=200)
    e.process(pkt(1, Side::Ask, 0, 105, 30));
    auto r = e.process(pkt(1, Side::Bid, 0, 100, 100));
    EXPECT_EQ(r.outcome, Outcome::Buy);
    ASSERT_TRUE(r.order.has_value());
    EXPECT_EQ(r.order->quantity, 70u);
    // Sell: ask 255 vs bid 100 -> imb 155
    r = e.process(pkt(1, Side::Ask, 0, 105, 255));
    EXPECT_EQ(r.outcome, Outcome::Sell);
    // RiskReject: bid 255 vs ask 20 -> imb 235 > 200
    e.process(pkt(2, Side::Ask, 0, 105, 20));
    r = e.process(pkt(2, Side::Bid, 0, 100, 255));
    EXPECT_EQ(r.outcome, Outcome::RiskReject);
}
