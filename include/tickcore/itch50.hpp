#pragma once

#include "order_book.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace tickcore {

inline std::uint16_t read_be16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8) | p[1]);
}

inline std::uint32_t read_be32(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint32_t>(p[0]) << 24) |
           (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) |
           static_cast<std::uint32_t>(p[3]);
}

inline std::uint64_t read_be64(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint64_t>(read_be32(p)) << 32) | read_be32(p + 4);
}

inline void write_be32(std::uint8_t* p, std::uint32_t v) noexcept {
    p[0] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
    p[1] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
    p[2] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    p[3] = static_cast<std::uint8_t>(v & 0xFF);
}

inline void write_be64(std::uint8_t* p, std::uint64_t v) noexcept {
    write_be32(p, static_cast<std::uint32_t>(v >> 32));
    write_be32(p + 4, static_cast<std::uint32_t>(v & 0xFFFFFFFF));
}

struct ItchEvent {
    char type{0}; // 'A' = Add, 'X' = Cancel, 'D' = Delete, 'E' = Execute
    std::uint64_t order_ref{0};
    Side side{Side::Buy};
    std::uint32_t shares{0};
    std::int64_t price{0}; // integer ticks (price * 10000 in ITCH)
};

// Zero-copy NASDAQ ITCH 5.0 wire-format decoder
class Itch50Decoder {
    static std::size_t skip_length(char type) noexcept {
        switch (type) {
            case 'S': case 'W': return 12;
            case 'B': return 19;
            case 'Y': case 'N': return 20;
            case 'h': return 21;
            case 'H': return 25;
            case 'L': return 26;
            case 'K': return 28;
            case 'V': case 'J': case 'U': return 35;
            case 'C': return 36;
            case 'R': return 39;
            case 'F': case 'Q': return 40;
            case 'P': return 44;
            case 'O': return 48;
            case 'I': return 50;
            default: return 0;
        }
    }

public:
    static std::size_t decode(const std::uint8_t* data, std::size_t len, ItchEvent& out) noexcept {
        if (len < 1) return 0;
        const char msg_type = static_cast<char>(data[0]);
        switch (msg_type) {
            case 'A': { // Add Order (No MPID), 36 bytes
                if (len < 36) return 0;
                out.type = 'A';
                out.order_ref = read_be64(data + 11);
                out.side = (data[19] == 'B') ? Side::Buy : Side::Sell;
                out.shares = read_be32(data + 20);
                out.price = static_cast<std::int64_t>(read_be32(data + 32));
                return 36;
            }
            case 'X': { // Order Cancel, 23 bytes
                if (len < 23) return 0;
                out.type = 'X';
                out.order_ref = read_be64(data + 11);
                out.shares = read_be32(data + 19);
                return 23;
            }
            case 'D': { // Order Delete, 19 bytes
                if (len < 19) return 0;
                out.type = 'D';
                out.order_ref = read_be64(data + 11);
                return 19;
            }
            case 'E': { // Order Executed, 31 bytes
                if (len < 31) return 0;
                out.type = 'E';
                out.order_ref = read_be64(data + 11);
                out.shares = read_be32(data + 19);
                return 31;
            }
            default: {
                // Skip other ITCH 5.0 messages by their fixed length so a real feed keeps flowing.
                const std::size_t n = skip_length(msg_type);
                if (n == 0 || len < n) return 0;
                out.type = msg_type;
                return n;
            }
        }
    }
};

} // namespace tickcore