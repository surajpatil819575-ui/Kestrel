#include "bitboard.hpp"

#include <array>
#include <vector>

namespace kestrel::bb {

Bitboard PAWN_ATTACKS[COLOR_NB][SQUARE_NB];
Bitboard KNIGHT_ATTACKS[SQUARE_NB];
Bitboard KING_ATTACKS[SQUARE_NB];
Bitboard BETWEEN_BB[SQUARE_NB][SQUARE_NB];
Bitboard LINE_BB[SQUARE_NB][SQUARE_NB];
Magic ROOK_MAGICS[SQUARE_NB];
Magic BISHOP_MAGICS[SQUARE_NB];

namespace {

// Fixed-size storage for plain magic bitboards:
// Rook max 12 bits -> 4096 * 64 worst case; Bishop max 9 bits -> 512 * 64 worst case.
// Actual sum of table sizes is 102400 for rooks + 5248 for bishops.
Bitboard ROOK_ATTACK_TABLE[102400];
Bitboard BISHOP_ATTACK_TABLE[5248];

class SplitMix64 {
public:
    explicit SplitMix64(uint64_t seed) : state_(seed) {}

    uint64_t next() {
        uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    uint64_t sparse() {
        return next() & next() & next();
    }

private:
    uint64_t state_;
};

Bitboard sliding_attacks_slow(Square sq, Bitboard occupied, bool is_rook) {
    Bitboard attacks = 0;
    const int f0 = file_of(sq);
    const int r0 = rank_of(sq);

    const int rook_dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const int bishop_dirs[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    const auto& dirs = is_rook ? rook_dirs : bishop_dirs;

    for (const auto& d : dirs) {
        int f = f0 + d[0];
        int r = r0 + d[1];
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            const Square target = make_square(f, r);
            const Bitboard tbb = square_bb(target);
            attacks |= tbb;
            if (occupied & tbb) break;
            f += d[0];
            r += d[1];
        }
    }
    return attacks;
}

Bitboard sliding_mask(Square sq, bool is_rook) {
    Bitboard mask = 0;
    const int f0 = file_of(sq);
    const int r0 = rank_of(sq);

    if (is_rook) {
        for (int f = f0 + 1; f <= 6; ++f) mask |= square_bb(make_square(f, r0));
        for (int f = f0 - 1; f >= 1; --f) mask |= square_bb(make_square(f, r0));
        for (int r = r0 + 1; r <= 6; ++r) mask |= square_bb(make_square(f0, r));
        for (int r = r0 - 1; r >= 1; --r) mask |= square_bb(make_square(f0, r));
    } else {
        for (int f = f0 + 1, r = r0 + 1; f <= 6 && r <= 6; ++f, ++r) mask |= square_bb(make_square(f, r));
        for (int f = f0 + 1, r = r0 - 1; f <= 6 && r >= 1; ++f, --r) mask |= square_bb(make_square(f, r));
        for (int f = f0 - 1, r = r0 + 1; f >= 1 && r <= 6; --f, ++r) mask |= square_bb(make_square(f, r));
        for (int f = f0 - 1, r = r0 - 1; f >= 1 && r >= 1; --f, --r) mask |= square_bb(make_square(f, r));
    }
    return mask;
}

void init_magics(bool is_rook, Magic magics[SQUARE_NB], Bitboard* table) {
    SplitMix64 rng(is_rook ? 0x123456789ABCDEF0ULL : 0x0FEDCBA987654321ULL);
    Bitboard* current = table;

    std::array<Bitboard, 4096> occupancies{};
    std::array<Bitboard, 4096> reference{};
    std::array<int, 4096> epoch{};
    int current_epoch = 0;

    for (int s = 0; s < SQUARE_NB; ++s) {
        const Square sq = static_cast<Square>(s);
        Magic& m = magics[s];
        m.mask = sliding_mask(sq, is_rook);
        const int bits = popcount(m.mask);
        m.shift = static_cast<unsigned>(64 - bits);
        m.attacks = current;

        const unsigned size = 1U << bits;
        // Carry-Rippler subset enumeration over m.mask
        Bitboard occ = 0;
        unsigned count = 0;
        do {
            occupancies[count] = occ;
            reference[count] = sliding_attacks_slow(sq, occ, is_rook);
            ++count;
            occ = (occ - m.mask) & m.mask;
        } while (occ != 0);

        while (true) {
            const uint64_t candidate = rng.sparse();
            if (popcount((m.mask * candidate) & 0xFF00000000000000ULL) < 6) {
                continue;
            }
            ++current_epoch;
            bool collision = false;
            for (unsigned i = 0; i < size; ++i) {
                const unsigned idx = static_cast<unsigned>((occupancies[i] * candidate) >> m.shift);
                if (epoch[idx] < current_epoch) {
                    epoch[idx] = current_epoch;
                    m.attacks[idx] = reference[i];
                } else if (m.attacks[idx] != reference[i]) {
                    collision = true;
                    break;
                }
            }
            if (!collision) {
                m.magic = candidate;
                break;
            }
        }

        current += size;
    }
}

void init_leapers() {
    for (int s = 0; s < SQUARE_NB; ++s) {
        const Square sq = static_cast<Square>(s);
        const Bitboard b = square_bb(sq);

        PAWN_ATTACKS[WHITE][s] = pawn_attacks<WHITE>(b);
        PAWN_ATTACKS[BLACK][s] = pawn_attacks<BLACK>(b);

        const int f0 = file_of(sq);
        const int r0 = rank_of(sq);

        Bitboard knights = 0;
        const int knight_jumps[8][2] = {
            {1, 2}, {2, 1}, {2, -1}, {1, -2},
            {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
        };
        for (const auto& j : knight_jumps) {
            const int f = f0 + j[0];
            const int r = r0 + j[1];
            if (f >= 0 && f < 8 && r >= 0 && r < 8) {
                knights |= square_bb(make_square(f, r));
            }
        }
        KNIGHT_ATTACKS[s] = knights;

        Bitboard kings = 0;
        for (int df = -1; df <= 1; ++df) {
            for (int dr = -1; dr <= 1; ++dr) {
                if (df == 0 && dr == 0) continue;
                const int f = f0 + df;
                const int r = r0 + dr;
                if (f >= 0 && f < 8 && r >= 0 && r < 8) {
                    kings |= square_bb(make_square(f, r));
                }
            }
        }
        KING_ATTACKS[s] = kings;
    }
}

void init_lines() {
    for (int s1 = 0; s1 < SQUARE_NB; ++s1) {
        for (int s2 = 0; s2 < SQUARE_NB; ++s2) {
            BETWEEN_BB[s1][s2] = 0;
            LINE_BB[s1][s2] = 0;
            if (s1 == s2) continue;

            const Square sq1 = static_cast<Square>(s1);
            const Square sq2 = static_cast<Square>(s2);
            const Bitboard b1 = square_bb(sq1);
            const Bitboard b2 = square_bb(sq2);

            if (rook_attacks(sq1, 0) & b2) {
                LINE_BB[s1][s2] = (rook_attacks(sq1, 0) & rook_attacks(sq2, 0)) | b1 | b2;
                BETWEEN_BB[s1][s2] = rook_attacks(sq1, b2) & rook_attacks(sq2, b1);
            } else if (bishop_attacks(sq1, 0) & b2) {
                LINE_BB[s1][s2] = (bishop_attacks(sq1, 0) & bishop_attacks(sq2, 0)) | b1 | b2;
                BETWEEN_BB[s1][s2] = bishop_attacks(sq1, b2) & bishop_attacks(sq2, b1);
            }
        }
    }
}

} // namespace

void init() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    init_leapers();
    init_magics(true, ROOK_MAGICS, ROOK_ATTACK_TABLE);
    init_magics(false, BISHOP_MAGICS, BISHOP_ATTACK_TABLE);
    init_lines();
}

} // namespace kestrel::bb
