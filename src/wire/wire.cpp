#include "wire/wire.h"

namespace tickpath::wire {

std::uint64_t unstuffBits(const std::uint64_t packet) {
    std::uint64_t result = 0;
    int outputBitPos = 0;
    int consecutiveOnes = 0;

    int i = 0;
    while (i < 64 && outputBitPos < kPayloadBits) {
        const bool bit = packet >> i & 0x1;

        if (bit) {
            consecutiveOnes++;
            result |= 1ULL << outputBitPos;
            outputBitPos++;

            if (consecutiveOnes == 5) {
                consecutiveOnes = 0;
                i += 2;          // skip the stuffed 0
                continue;
            }
        } else {
            consecutiveOnes = 0;
            outputBitPos++;
        }
        i++;
    }
    return result;
}

// Inverse of the above: emit payload bits LSB-first, inserting a 0 after
// every run of 5 consecutive 1s.
std::uint64_t stuffBits(const std::uint64_t payload49) {
    std::uint64_t out = 0;
    int outPos = 0;
    int consecutiveOnes = 0;

    for (int i = 0; i < kPayloadBits; ++i) {
        const bool bit = payload49 >> i & 0x1;
        if (bit) {
            out |= 1ULL << outPos;
            ++outPos;
            if (++consecutiveOnes == 5) {
                // stuffed 0: outPos advances, bit stays 0
                ++outPos;
                consecutiveOnes = 0;
            }
        } else {
            ++outPos;            // emit 0
            consecutiveOnes = 0;
        }
    }
    return out;                  // zero-padded above outPos by construction
}

std::uint64_t encode(const MarketUpdate& msg) {
    std::uint64_t p = 0;
    p |= (static_cast<std::uint64_t>(msg.symbol) & 0x0FFFFFFFULL);          // 0-27
    p |= (static_cast<std::uint64_t>(msg.level & 0x0F)) << 28;              // 28-31
    p |= (static_cast<std::uint64_t>(msg.side == Side::Ask ? 1 : 0)) << 32; // 32
    p |= (static_cast<std::uint64_t>(msg.quantity & 0xFF)) << 33;           // 33-40
    p |= (static_cast<std::uint64_t>(msg.price_ticks & 0xFF)) << 41;        // 41-48
    return stuffBits(p);
}

std::optional<MarketUpdate> decode(const std::uint64_t packet) {
    const std::uint64_t payload = unstuffBits(packet);

    // Round-trip validity: a well-formed packet re-stuffs to itself exactly.
    if (stuffBits(payload) != packet) return std::nullopt;

    MarketUpdate m{};
    m.symbol      = static_cast<std::uint32_t>(payload & 0x0FFFFFFFULL);
    m.level       = static_cast<std::uint8_t>((payload >> 28) & 0x0F);
    m.side        = ((payload >> 32) & 0x1) ? Side::Ask : Side::Bid;
    m.quantity    = static_cast<std::uint32_t>((payload >> 33) & 0xFF);
    m.price_ticks = static_cast<std::int32_t>((payload >> 41) & 0xFF);
    return m;
}

}  // namespace tickpath::wire
