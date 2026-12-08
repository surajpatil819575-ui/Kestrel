#include "eval.hpp"

#include "bitboard.hpp"

#include <algorithm>

namespace kestrel::eval {

namespace {

constexpr int PHASE_WEIGHTS[PIECE_TYPE_NB] = {0, 1, 1, 2, 4, 0};
constexpr int TOTAL_PHASE = 24;

// Helper to enter PST tables from White's perspective (a8..h8 at top, a1..h1 at bottom)
// and flip rank so index matches Square (a1=0 .. h8=63).
void fill_pst(std::array<TaperedScore, SQUARE_NB>& dst,
              const int (&mg_vis)[64],
              const int (&eg_vis)[64]) {
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            const int vis_idx = (7 - rank) * 8 + file;
            const Square sq = make_square(file, rank);
            dst[sq] = TaperedScore{mg_vis[vis_idx], eg_vis[vis_idx]};
        }
    }
}

EvalParams make_default_params() {
    EvalParams p;

    p.piece_value[PAWN]   = {100, 120};
    p.piece_value[KNIGHT] = {320, 310};
    p.piece_value[BISHOP] = {335, 335};
    p.piece_value[ROOK]   = {500, 535};
    p.piece_value[QUEEN]  = {930, 975};
    p.piece_value[KING]   = {0, 0};

    constexpr int PAWN_MG[64] = {
          0,   0,   0,   0,   0,   0,   0,   0,
         50,  50,  50,  50,  50,  50,  50,  50,
         10,  10,  20,  30,  30,  20,  10,  10,
          5,   5,  10,  27,  27,  10,   5,   5,
          0,   0,   0,  24,  24,   0,   0,   0,
          5,  -5, -10,   0,   0, -10,  -5,   5,
          5,  10,  10, -22, -22,  10,  10,   5,
          0,   0,   0,   0,   0,   0,   0,   0
    };
    constexpr int PAWN_EG[64] = {
          0,   0,   0,   0,   0,   0,   0,   0,
         80,  80,  80,  80,  80,  80,  80,  80,
         45,  45,  45,  45,  45,  45,  45,  45,
         25,  25,  25,  25,  25,  25,  25,  25,
         10,  10,  10,  10,  10,  10,  10,  10,
          0,   0,   0,   0,   0,   0,   0,   0,
         -5,  -5,  -5,  -5,  -5,  -5,  -5,  -5,
          0,   0,   0,   0,   0,   0,   0,   0
    };

    constexpr int KNIGHT_MG[64] = {
        -50, -40, -30, -30, -30, -30, -40, -50,
        -40, -20,   0,   5,   5,   0, -20, -40,
        -30,   5,  15,  20,  20,  15,   5, -30,
        -30,   5,  18,  22,  22,  18,   5, -30,
        -30,   0,  18,  22,  22,  18,   0, -30,
        -30,   5,  12,  15,  15,  12,   5, -30,
        -40, -20,   0,   5,   5,   0, -20, -40,
        -50, -40, -30, -30, -30, -30, -40, -50
    };
    constexpr int KNIGHT_EG[64] = {
        -45, -35, -25, -25, -25, -25, -35, -45,
        -35, -15,   0,   5,   5,   0, -15, -35,
        -25,   0,  10,  15,  15,  10,   0, -25,
        -25,   5,  15,  20,  20,  15,   5, -25,
        -25,   5,  15,  20,  20,  15,   5, -25,
        -25,   0,  10,  15,  15,  10,   0, -25,
        -35, -15,   0,   5,   5,   0, -15, -35,
        -45, -35, -25, -25, -25, -25, -35, -45
    };

    constexpr int BISHOP_MG[64] = {
        -20, -10, -10, -10, -10, -10, -10, -20,
        -10,   5,   0,   0,   0,   0,   5, -10,
        -10,  10,  10,  12,  12,  10,  10, -10,
        -10,   0,  12,  15,  15,  12,   0, -10,
        -10,   5,  10,  15,  15,  10,   5, -10,
        -10,   5,   8,  10,  10,   8,   5, -10,
        -10,  10,   0,   0,   0,   0,  10, -10,
        -20, -10, -10, -10, -10, -10, -10, -20
    };
    constexpr int BISHOP_EG[64] = {
        -15,  -8,  -8,  -8,  -8,  -8,  -8, -15,
         -8,   0,   2,   2,   2,   2,   0,  -8,
         -8,   2,   8,  10,  10,   8,   2,  -8,
         -8,   2,  10,  14,  14,  10,   2,  -8,
         -8,   2,  10,  14,  14,  10,   2,  -8,
         -8,   2,   8,  10,  10,   8,   2,  -8,
         -8,   0,   2,   2,   2,   2,   0,  -8,
        -15,  -8,  -8,  -8,  -8,  -8,  -8, -15
    };

    constexpr int ROOK_MG[64] = {
          5,  10,  10,  10,  10,  10,  10,   5,
         15,  20,  20,  20,  20,  20,  20,  15,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
          0,   0,   5,  10,  10,   5,   0,   0
    };
    constexpr int ROOK_EG[64] = {
         10,  10,  10,  10,  10,  10,  10,  10,
         12,  12,  12,  12,  12,  12,  12,  12,
          0,   0,   0,   0,   0,   0,   0,   0,
          0,   0,   0,   0,   0,   0,   0,   0,
          0,   0,   0,   0,   0,   0,   0,   0,
          0,   0,   0,   0,   0,   0,   0,   0,
          0,   0,   0,   0,   0,   0,   0,   0,
         -5,  -5,   0,   0,   0,   0,  -5,  -5
    };

    constexpr int QUEEN_MG[64] = {
        -20, -10, -10,  -5,  -5, -10, -10, -20,
        -10,   0,   0,   0,   0,   0,   0, -10,
        -10,   0,   5,   5,   5,   5,   0, -10,
         -5,   0,   5,   5,   5,   5,   0,  -5,
          0,   0,   5,   5,   5,   5,   0,  -5,
        -10,   5,   5,   5,   5,   5,   0, -10,
        -10,   0,   5,   0,   0,   0,   0, -10,
        -20, -10, -10,  -5,  -5, -10, -10, -20
    };
    constexpr int QUEEN_EG[64] = {
        -20, -10, -10,  -5,  -5, -10, -10, -20,
        -10,   0,   0,   0,   0,   0,   0, -10,
        -10,   0,   8,   8,   8,   8,   0, -10,
         -5,   0,   8,  12,  12,   8,   0,  -5,
         -5,   0,   8,  12,  12,   8,   0,  -5,
        -10,   0,   8,   8,   8,   8,   0, -10,
        -10,   0,   0,   0,   0,   0,   0, -10,
        -20, -10, -10,  -5,  -5, -10, -10, -20
    };

    constexpr int KING_MG[64] = {
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -20, -30, -30, -40, -40, -30, -30, -20,
        -10, -20, -20, -20, -20, -20, -20, -10,
         15,  15,   0,   0,   0,   0,  15,  15,
         20,  30,  10,   0,   0,  10,  30,  20
    };
    constexpr int KING_EG[64] = {
        -50, -30, -30, -30, -30, -30, -30, -50,
        -30, -10,   0,   0,   0,   0, -10, -30,
        -30,   0,  20,  30,  30,  20,   0, -30,
        -30,   0,  30,  40,  40,  30,   0, -30,
        -30,   0,  30,  40,  40,  30,   0, -30,
        -30,   0,  20,  30,  30,  20,   0, -30,
        -30, -15,   0,   0,   0,   0, -15, -30,
        -50, -30, -30, -30, -30, -30, -30, -50
    };

    fill_pst(p.pst[PAWN], PAWN_MG, PAWN_EG);
    fill_pst(p.pst[KNIGHT], KNIGHT_MG, KNIGHT_EG);
    fill_pst(p.pst[BISHOP], BISHOP_MG, BISHOP_EG);
    fill_pst(p.pst[ROOK], ROOK_MG, ROOK_EG);
    fill_pst(p.pst[QUEEN], QUEEN_MG, QUEEN_EG);
    fill_pst(p.pst[KING], KING_MG, KING_EG);

    p.passed_pawn_bonus = {
        TaperedScore{0, 0},
        TaperedScore{5, 10},
        TaperedScore{10, 18},
        TaperedScore{18, 30},
        TaperedScore{32, 52},
        TaperedScore{55, 85},
        TaperedScore{90, 135},
        TaperedScore{0, 0}
    };

    return p;
}

constexpr Bitboard FILE_MASKS[8] = {
    bb::FILE_A, bb::FILE_B, bb::FILE_C, bb::FILE_D,
    bb::FILE_E, bb::FILE_F, bb::FILE_G, bb::FILE_H
};

constexpr Bitboard ADJACENT_FILES[8] = {
    bb::FILE_B,
    bb::FILE_A | bb::FILE_C,
    bb::FILE_B | bb::FILE_D,
    bb::FILE_C | bb::FILE_E,
    bb::FILE_D | bb::FILE_F,
    bb::FILE_E | bb::FILE_G,
    bb::FILE_F | bb::FILE_H,
    bb::FILE_G
};

Bitboard passed_pawn_mask(Color us, Square sq) {
    const int f = file_of(sq);
    const int r = rank_of(sq);
    Bitboard ahead_ranks = 0;
    if (us == WHITE) {
        for (int rr = r + 1; rr < 8; ++rr) ahead_ranks |= (bb::RANK_1 << (rr * 8));
    } else {
        for (int rr = 0; rr < r; ++rr) ahead_ranks |= (bb::RANK_1 << (rr * 8));
    }
    return ahead_ranks & (FILE_MASKS[f] | ADJACENT_FILES[f]);
}

template <Color Us>
TaperedScore evaluate_side(const Position& pos, const EvalParams& params, int& phase) {
    TaperedScore score{};
    const Bitboard our_pawns = pos.pieces(Us, PAWN);
    const Bitboard their_pawns = pos.pieces(~Us, PAWN);

    for (int pt_idx = PAWN; pt_idx <= KING; ++pt_idx) {
        const PieceType pt = static_cast<PieceType>(pt_idx);
        Bitboard pieces = pos.pieces(Us, pt);
        while (pieces) {
            const Square sq = bb::pop_lsb(pieces);
            const Square rsq = relative_square(Us, sq);
            score += params.piece_value[pt];
            score += params.pst[pt][rsq];
            phase += PHASE_WEIGHTS[pt];

            if (pt == PAWN) {
                const int f = file_of(sq);
                if (bb::popcount(our_pawns & FILE_MASKS[f]) > 1) {
                    score += params.doubled_pawn;
                }
                if ((our_pawns & ADJACENT_FILES[f]) == 0) {
                    score += params.isolated_pawn;
                }
                if ((their_pawns & passed_pawn_mask(Us, sq)) == 0) {
                    score += params.passed_pawn_bonus[relative_rank(Us, rank_of(sq))];
                }
            } else if (pt == ROOK) {
                const int f = file_of(sq);
                if ((our_pawns & FILE_MASKS[f]) == 0) {
                    if ((their_pawns & FILE_MASKS[f]) == 0) {
                        score += params.rook_open_file;
                    } else {
                        score += params.rook_semi_open_file;
                    }
                }
            }
        }
    }

    if (bb::popcount(pos.pieces(Us, BISHOP)) >= 2) {
        score += params.bishop_pair;
    }

    return score;
}

} // namespace

const EvalParams& default_params() {
    static const EvalParams PARAMS = make_default_params();
    return PARAMS;
}

Score evaluate(const Position& pos) {
    return evaluate(pos, default_params());
}

Score evaluate(const Position& pos, const EvalParams& params) {
    int phase = 0;
    const TaperedScore white_score = evaluate_side<WHITE>(pos, params, phase);
    const TaperedScore black_score = evaluate_side<BLACK>(pos, params, phase);

    TaperedScore total = white_score - black_score;
    if (pos.side_to_move() == WHITE) {
        total += params.tempo_bonus;
    } else {
        total -= params.tempo_bonus;
    }

    const int clamped_phase = std::clamp(phase, 0, TOTAL_PHASE);
    const Score mg_score = total.mg;
    const Score eg_score = total.eg;
    const Score blended = (mg_score * clamped_phase + eg_score * (TOTAL_PHASE - clamped_phase)) / TOTAL_PHASE;

    return (pos.side_to_move() == WHITE) ? blended : -blended;
}

} // namespace kestrel::eval
