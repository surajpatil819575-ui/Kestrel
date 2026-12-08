#pragma once

#include "types.hpp"

#include <bit>
#include <cstdint>

namespace kestrel::bb {

inline constexpr Bitboard FILE_A = 0x0101010101010101ULL;
inline constexpr Bitboard FILE_B = FILE_A << 1;
inline constexpr Bitboard FILE_C = FILE_A << 2;
inline constexpr Bitboard FILE_D = FILE_A << 3;
inline constexpr Bitboard FILE_E = FILE_A << 4;
inline constexpr Bitboard FILE_F = FILE_A << 5;
inline constexpr Bitboard FILE_G = FILE_A << 6;
inline constexpr Bitboard FILE_H = FILE_A << 7;

inline constexpr Bitboard RANK_1 = 0x00000000000000FFULL;
inline constexpr Bitboard RANK_2 = RANK_1 << 8;
inline constexpr Bitboard RANK_3 = RANK_1 << 16;
inline constexpr Bitboard RANK_4 = RANK_1 << 24;
inline constexpr Bitboard RANK_5 = RANK_1 << 32;
inline constexpr Bitboard RANK_6 = RANK_1 << 40;
inline constexpr Bitboard RANK_7 = RANK_1 << 48;
inline constexpr Bitboard RANK_8 = RANK_1 << 56;

constexpr Bitboard square_bb(Square sq) {
    return 1ULL << static_cast<unsigned>(sq);
}

inline int popcount(Bitboard b) {
    return std::popcount(b);
}

inline Square lsb(Bitboard b) {
    return static_cast<Square>(std::countr_zero(b));
}

inline Square pop_lsb(Bitboard& b) {
    const Square sq = lsb(b);
    b &= (b - 1);
    return sq;
}

template <Color C>
constexpr Bitboard pawn_pushes(Bitboard pawns) {
    if constexpr (C == WHITE) {
        return pawns << 8;
    } else {
        return pawns >> 8;
    }
}

template <Color C>
constexpr Bitboard pawn_east_attacks(Bitboard pawns) {
    if constexpr (C == WHITE) {
        return (pawns & ~FILE_H) << 9;
    } else {
        return (pawns & ~FILE_H) >> 7;
    }
}

template <Color C>
constexpr Bitboard pawn_west_attacks(Bitboard pawns) {
    if constexpr (C == WHITE) {
        return (pawns & ~FILE_A) << 7;
    } else {
        return (pawns & ~FILE_A) >> 9;
    }
}

template <Color C>
constexpr Bitboard pawn_attacks(Bitboard pawns) {
    return pawn_east_attacks<C>(pawns) | pawn_west_attacks<C>(pawns);
}

struct Magic {
    Bitboard* attacks;
    Bitboard mask;
    uint64_t magic;
    unsigned shift;

    unsigned index(Bitboard occupied) const {
        return static_cast<unsigned>(((occupied & mask) * magic) >> shift);
    }
};

extern Bitboard PAWN_ATTACKS[COLOR_NB][SQUARE_NB];
extern Bitboard KNIGHT_ATTACKS[SQUARE_NB];
extern Bitboard KING_ATTACKS[SQUARE_NB];
extern Bitboard BETWEEN_BB[SQUARE_NB][SQUARE_NB];
extern Bitboard LINE_BB[SQUARE_NB][SQUARE_NB];
extern Magic ROOK_MAGICS[SQUARE_NB];
extern Magic BISHOP_MAGICS[SQUARE_NB];

void init();

inline Bitboard knight_attacks(Square sq) {
    return KNIGHT_ATTACKS[sq];
}

inline Bitboard king_attacks(Square sq) {
    return KING_ATTACKS[sq];
}

inline Bitboard pawn_attacks(Color c, Square sq) {
    return PAWN_ATTACKS[c][sq];
}

inline Bitboard bishop_attacks(Square sq, Bitboard occupied) {
    const Magic& m = BISHOP_MAGICS[sq];
    return m.attacks[m.index(occupied)];
}

inline Bitboard rook_attacks(Square sq, Bitboard occupied) {
    const Magic& m = ROOK_MAGICS[sq];
    return m.attacks[m.index(occupied)];
}

inline Bitboard queen_attacks(Square sq, Bitboard occupied) {
    return bishop_attacks(sq, occupied) | rook_attacks(sq, occupied);
}

inline Bitboard between_bb(Square s1, Square s2) {
    return BETWEEN_BB[s1][s2];
}

inline Bitboard line_bb(Square s1, Square s2) {
    return LINE_BB[s1][s2];
}

} // namespace kestrel::bb
