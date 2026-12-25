#include "wire/wire.h"
#include <gtest/gtest.h>
using namespace tickpath::wire;

static MarketUpdate mk(std::uint32_t sym, Side s, std::uint8_t lvl,
                       std::int32_t px, std::uint32_t q) {
    return MarketUpdate{sym, s, lvl, px, q};
}

TEST(Stuffing, RoundTripSimple) {
    auto m = mk(42, Side::Bid, 3, 100, 55);
    auto d = decode(encode(m));
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->symbol, 42u);
    EXPECT_EQ(d->side, Side::Bid);
    EXPECT_EQ(d->level, 3);
    EXPECT_EQ(d->price_ticks, 100);
    EXPECT_EQ(d->quantity, 55u);
}

// The stuffing stress case: long runs of 1s across field boundaries.
TEST(Stuffing, AllOnesPayloadSurvives) {
    auto m = mk(kMaxSymbol, Side::Ask, 15, 255, 255);  // 49 ones -> 9 stuffed 0s
    auto pkt = encode(m);
    auto d = decode(pkt);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->symbol, kMaxSymbol);
    EXPECT_EQ(d->level, 15);
    EXPECT_EQ(d->price_ticks, 255);
    EXPECT_EQ(d->quantity, 255u);
}

TEST(Stuffing, FiveOnesBoundaryInQuantity) {
    // qty=0xF8 (11111000b) puts exactly five 1s at the top of the qty field
    auto m = mk(0, Side::Bid, 0, 0, 0xF8);
    auto d = decode(encode(m));
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->quantity, 0xF8u);
}

TEST(Stuffing, CorruptionRejected) {
    auto pkt = encode(mk(7, Side::Bid, 1, 10, 20));
    // dirty a high padding bit -> re-stuff check must fail
    EXPECT_FALSE(decode(pkt | (1ULL << 63)).has_value());
}

TEST(Stuffing, ZeroPayloadIsValid) {
    // all-zero payload stuffs to all-zero packet; legal (symbol 0, remove@0)
    auto d = decode(0);
    ASSERT_TRUE(d.has_value());
    EXPECT_EQ(d->symbol, 0u);
    EXPECT_EQ(d->quantity, 0u);
}
