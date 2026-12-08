#pragma once

#include <cstdint>
#include <string>

namespace kestrel {

using Bitboard = uint64_t;
using Key = uint64_t;
using Score = int32_t;

inline constexpr int MAX_PLY = 128;
inline constexpr int MAX_MOVES = 256;

inline constexpr Score SCORE_ZERO = 0;
inline constexpr Score SCORE_INF = 32000;
inline constexpr Score SCORE_MATE = 31000;
inline constexpr Score SCORE_MATE_IN_MAX = SCORE_MATE - MAX_PLY;
inline constexpr Score SCORE_NONE = 32001;

enum Color : uint8_t {
    WHITE = 0,
    BLACK = 1,
    COLOR_NB = 2
};

constexpr Color operator~(Color c) {
    return static_cast<Color>(c ^ 1);
}

enum PieceType : uint8_t {
    PAWN = 0,
    KNIGHT = 1,
    BISHOP = 2,
    ROOK = 3,
    QUEEN = 4,
    KING = 5,
    PIECE_TYPE_NB = 6,
    NO_PIECE_TYPE = 7
};

enum Piece : uint8_t {
    W_PAWN = 0,
    W_KNIGHT = 1,
    W_BISHOP = 2,
    W_ROOK = 3,
    W_QUEEN = 4,
    W_KING = 5,
    B_PAWN = 8,
    B_KNIGHT = 9,
    B_BISHOP = 10,
    B_ROOK = 11,
    B_QUEEN = 12,
    B_KING = 13,
    NO_PIECE = 14,
    PIECE_NB = 16
};

constexpr Piece make_piece(Color c, PieceType pt) {
    return static_cast<Piece>((static_cast<uint8_t>(c) << 3) | static_cast<uint8_t>(pt));
}

constexpr Color color_of(Piece p) {
    return static_cast<Color>(static_cast<uint8_t>(p) >> 3);
}

constexpr PieceType type_of(Piece p) {
    return static_cast<PieceType>(static_cast<uint8_t>(p) & 7);
}

enum Square : uint8_t {
    SQ_A1, SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2, SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQ_NONE = 64,
    SQUARE_NB = 64
};

constexpr int file_of(Square sq) { return static_cast<int>(sq) & 7; }
constexpr int rank_of(Square sq) { return static_cast<int>(sq) >> 3; }

constexpr Square make_square(int file, int rank) {
    return static_cast<Square>((rank << 3) | file);
}

constexpr Square relative_square(Color c, Square sq) {
    return static_cast<Square>(static_cast<int>(sq) ^ (static_cast<int>(c) * 56));
}

constexpr int relative_rank(Color c, int rank) {
    return c == WHITE ? rank : (7 - rank);
}

enum CastlingRights : uint8_t {
    NO_CASTLING = 0,
    WHITE_OO = 1 << 0,
    WHITE_OOO = 1 << 1,
    BLACK_OO = 1 << 2,
    BLACK_OOO = 1 << 3,
    WHITE_CASTLING = WHITE_OO | WHITE_OOO,
    BLACK_CASTLING = BLACK_OO | BLACK_OOO,
    ALL_CASTLING = WHITE_CASTLING | BLACK_CASTLING
};

enum MoveFlags : uint16_t {
    MOVE_QUIET = 0,
    MOVE_DOUBLE_PUSH = 1,
    MOVE_KING_CASTLE = 2,
    MOVE_QUEEN_CASTLE = 3,
    MOVE_CAPTURE = 4,
    MOVE_EP_CAPTURE = 5,
    MOVE_PROMO_N = 8,
    MOVE_PROMO_B = 9,
    MOVE_PROMO_R = 10,
    MOVE_PROMO_Q = 11,
    MOVE_PROMO_N_CAP = 12,
    MOVE_PROMO_B_CAP = 13,
    MOVE_PROMO_R_CAP = 14,
    MOVE_PROMO_Q_CAP = 15
};

// Packed 16-bit move: bits 0..5 = from, bits 6..11 = to, bits 12..15 = flags
class Move {
public:
    constexpr Move() = default;
    constexpr explicit Move(uint16_t raw) : data_(raw) {}
    constexpr Move(Square from, Square to, MoveFlags flags = MOVE_QUIET)
        : data_(static_cast<uint16_t>(
              static_cast<uint16_t>(from) |
              (static_cast<uint16_t>(to) << 6) |
              (static_cast<uint16_t>(flags) << 12))) {}

    static constexpr Move none() { return Move(0); }

    constexpr Square from() const { return static_cast<Square>(data_ & 0x3Fu); }
    constexpr Square to() const { return static_cast<Square>((data_ >> 6) & 0x3Fu); }
    constexpr MoveFlags flags() const { return static_cast<MoveFlags>((data_ >> 12) & 0xFu); }
    constexpr uint16_t raw() const { return data_; }

    constexpr bool is_none() const { return data_ == 0; }
    constexpr bool is_capture() const { return (flags() & 4u) != 0; }
    constexpr bool is_promotion() const { return (flags() & 8u) != 0; }
    constexpr bool is_en_passant() const { return flags() == MOVE_EP_CAPTURE; }
    constexpr bool is_castling() const {
        return flags() == MOVE_KING_CASTLE || flags() == MOVE_QUEEN_CASTLE;
    }
    constexpr bool is_double_push() const { return flags() == MOVE_DOUBLE_PUSH; }

    constexpr PieceType promotion_type() const {
        return static_cast<PieceType>((flags() & 3u) + KNIGHT);
    }

    constexpr bool operator==(const Move& other) const = default;

    std::string to_uci() const {
        if (is_none()) return "0000";
        std::string s;
        s.reserve(5);
        s.push_back(static_cast<char>('a' + file_of(from())));
        s.push_back(static_cast<char>('1' + rank_of(from())));
        s.push_back(static_cast<char>('a' + file_of(to())));
        s.push_back(static_cast<char>('1' + rank_of(to())));
        if (is_promotion()) {
            constexpr char promo_chars[] = {'n', 'b', 'r', 'q'};
            s.push_back(promo_chars[flags() & 3u]);
        }
        return s;
    }

private:
    uint16_t data_ = 0;
};

inline std::string square_to_string(Square sq) {
    if (sq >= SQUARE_NB) return "-";
    std::string s(2, ' ');
    s[0] = static_cast<char>('a' + file_of(sq));
    s[1] = static_cast<char>('1' + rank_of(sq));
    return s;
}

inline Square string_to_square(const std::string& s) {
    if (s.size() != 2 || s[0] < 'a' || s[0] > 'h' || s[1] < '1' || s[1] > '8') {
        return SQ_NONE;
    }
    return make_square(s[0] - 'a', s[1] - '1');
}

} // namespace kestrel
