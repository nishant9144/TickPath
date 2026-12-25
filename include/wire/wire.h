#pragma once

// Bit-stuffed wire protocol.
//
// One packet = one uint64_t. The 49-bit payload (LSB-first) is bit-stuffed: a 0 is inserted after
// every 5 consecutive 1s, then zero-padded to 64 bits.
//
// Payload layout (bit 0 = LSB):
//   bits  0-27 : symbol_id   (28 bits)
//   bits 28-31 : level       (4 bits, 0..15)
//   bit     32 : side        (0=Bid, 1=Ask)
//   bits 33-40 : quantity    (8 bits, 0 = remove level)
//   bits 41-48 : price ticks (8 bits)
//
// Validity: decode unstuffs 49 bits, then RE-STUFFS and compares against the
// original packet. Any corruption (bad stuffing, dirty padding) fails the
// round-trip and returns nullopt.

#include <cstdint>
#include <cstddef>
#include <optional>

namespace tickpath::wire {

enum class Side : std::uint8_t { Bid = 0, Ask = 1 };

inline constexpr std::uint32_t kMaxSymbol   = (1u << 28) - 1;
inline constexpr std::uint8_t  kMaxLevelVal = 15;   // 4 bits
inline constexpr int           kPayloadBits = 49;

struct MarketUpdate {
    std::uint32_t symbol;       // 0 .. 2^28-1
    Side          side;
    std::uint8_t  level;        // 0..15
    std::int32_t  price_ticks;  // 0..255 on the wire
    std::uint32_t quantity;     // 0..255 on the wire; 0 = remove
};

// --- bit (un)stuffing --------------------------------------------------------
// Scans from bit 0 and skips the stuffed 0 after 5 consecutive 1s. Taken from
// https://github.com/nishant9144/Order-book (functions.cpp).
std::uint64_t unstuffBits(std::uint64_t packet);

// Inverse: stuff a 49-bit payload (insert 0 after every 5 consecutive 1s).
std::uint64_t stuffBits(std::uint64_t payload49);

// --- codec -------------------------------------------------------------------
// Encode: pack fields into the 49-bit payload, stuff, return the wire packet.
// Field ranges are masked to their widths (caller owns range discipline).
std::uint64_t encode(const MarketUpdate& msg);

// Decode: unstuff, verify by re-stuffing (round-trip check), unpack fields.
// Returns nullopt on any mismatch (corrupt stuffing / dirty padding).
std::optional<MarketUpdate> decode(std::uint64_t packet);

}  // namespace tickpath::wire
