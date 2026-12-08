#include "movegen.hpp"

#include "bitboard.hpp"

namespace kestrel::movegen {

namespace {

template <bool CapturesOnly>
void add_pawn_promotions(MoveList& list, Square from, Square to, bool is_capture) {
    if (is_capture) {
        list.push(Move(from, to, MOVE_PROMO_Q_CAP));
        list.push(Move(from, to, MOVE_PROMO_R_CAP));
        list.push(Move(from, to, MOVE_PROMO_B_CAP));
        list.push(Move(from, to, MOVE_PROMO_N_CAP));
    } else if constexpr (!CapturesOnly) {
        list.push(Move(from, to, MOVE_PROMO_Q));
        list.push(Move(from, to, MOVE_PROMO_R));
        list.push(Move(from, to, MOVE_PROMO_B));
        list.push(Move(from, to, MOVE_PROMO_N));
    }
}

template <Color Us, bool CapturesOnly>
void generate_pawns(const Position& pos, MoveList& list) {
    constexpr Color Them = ~Us;
    constexpr int Up = (Us == WHITE) ? 8 : -8;
    constexpr Bitboard PromoRank = (Us == WHITE) ? bb::RANK_7 : bb::RANK_2;
    constexpr Bitboard Rank3 = (Us == WHITE) ? bb::RANK_3 : bb::RANK_6;

    const Bitboard pawns = pos.pieces(Us, PAWN);
    const Bitboard empty = ~pos.occupied();
    const Bitboard enemies = pos.pieces(Them);

    const Bitboard promo_pawns = pawns & PromoRank;
    const Bitboard non_promo_pawns = pawns & ~PromoRank;

    // Quiet single & double pushes
    if constexpr (!CapturesOnly) {
        Bitboard single_pushes = bb::pawn_pushes<Us>(non_promo_pawns) & empty;
        Bitboard double_pushes = bb::pawn_pushes<Us>(single_pushes & Rank3) & empty;

        while (single_pushes) {
            const Square to = bb::pop_lsb(single_pushes);
            list.push(Move(static_cast<Square>(to - Up), to, MOVE_QUIET));
        }
        while (double_pushes) {
            const Square to = bb::pop_lsb(double_pushes);
            list.push(Move(static_cast<Square>(to - Up * 2), to, MOVE_DOUBLE_PUSH));
        }
    }

    // Quiet promotions (generate in main search; in qsearch also include queen promotion!)
    Bitboard promo_pushes = bb::pawn_pushes<Us>(promo_pawns) & empty;
    while (promo_pushes) {
        const Square to = bb::pop_lsb(promo_pushes);
        const Square from = static_cast<Square>(to - Up);
        if constexpr (CapturesOnly) {
            list.push(Move(from, to, MOVE_PROMO_Q));
        } else {
            add_pawn_promotions<false>(list, from, to, false);
        }
    }

    // Diagonal captures (non-promotions)
    constexpr int EastOffset = (Us == WHITE) ? 9 : -7;
    constexpr int WestOffset = (Us == WHITE) ? 7 : -9;

    Bitboard east_caps = bb::pawn_east_attacks<Us>(non_promo_pawns) & enemies;
    Bitboard west_caps = bb::pawn_west_attacks<Us>(non_promo_pawns) & enemies;
    while (east_caps) {
        const Square to = bb::pop_lsb(east_caps);
        list.push(Move(static_cast<Square>(to - EastOffset), to, MOVE_CAPTURE));
    }
    while (west_caps) {
        const Square to = bb::pop_lsb(west_caps);
        list.push(Move(static_cast<Square>(to - WestOffset), to, MOVE_CAPTURE));
    }

    // Diagonal promotion captures
    Bitboard promo_east_caps = bb::pawn_east_attacks<Us>(promo_pawns) & enemies;
    Bitboard promo_west_caps = bb::pawn_west_attacks<Us>(promo_pawns) & enemies;
    while (promo_east_caps) {
        const Square to = bb::pop_lsb(promo_east_caps);
        add_pawn_promotions<CapturesOnly>(list, static_cast<Square>(to - EastOffset), to, true);
    }
    while (promo_west_caps) {
        const Square to = bb::pop_lsb(promo_west_caps);
        add_pawn_promotions<CapturesOnly>(list, static_cast<Square>(to - WestOffset), to, true);
    }

    // En passant
    const Square ep = pos.ep_square();
    if (ep != SQ_NONE) {
        Bitboard ep_attackers = bb::pawn_attacks(Them, ep) & non_promo_pawns;
        while (ep_attackers) {
            const Square from = bb::pop_lsb(ep_attackers);
            list.push(Move(from, ep, MOVE_EP_CAPTURE));
        }
    }
}

template <Color Us, PieceType PT, bool CapturesOnly>
void generate_piece_moves(const Position& pos, MoveList& list) {
    const Bitboard occ = pos.occupied();
    const Bitboard enemies = pos.pieces(~Us);
    const Bitboard target_mask = CapturesOnly ? enemies : ~pos.pieces(Us);

    Bitboard pieces = pos.pieces(Us, PT);
    while (pieces) {
        const Square from = bb::pop_lsb(pieces);
        Bitboard attacks = 0;
        if constexpr (PT == KNIGHT) attacks = bb::knight_attacks(from);
        else if constexpr (PT == BISHOP) attacks = bb::bishop_attacks(from, occ);
        else if constexpr (PT == ROOK) attacks = bb::rook_attacks(from, occ);
        else if constexpr (PT == QUEEN) attacks = bb::queen_attacks(from, occ);
        else if constexpr (PT == KING) attacks = bb::king_attacks(from);

        attacks &= target_mask;
        while (attacks) {
            const Square to = bb::pop_lsb(attacks);
            const MoveFlags flag = (enemies & bb::square_bb(to)) ? MOVE_CAPTURE : MOVE_QUIET;
            list.push(Move(from, to, flag));
        }
    }
}

template <Color Us>
void generate_castling(const Position& pos, MoveList& list) {
    const uint8_t cr = pos.castling_rights();
    const Bitboard occ = pos.occupied();
    constexpr Color Them = ~Us;

    if constexpr (Us == WHITE) {
        if ((cr & WHITE_OO) &&
            !(occ & (bb::square_bb(SQ_F1) | bb::square_bb(SQ_G1))) &&
            !pos.is_square_attacked(SQ_E1, Them) &&
            !pos.is_square_attacked(SQ_F1, Them) &&
            !pos.is_square_attacked(SQ_G1, Them)) {
            list.push(Move(SQ_E1, SQ_G1, MOVE_KING_CASTLE));
        }
        if ((cr & WHITE_OOO) &&
            !(occ & (bb::square_bb(SQ_B1) | bb::square_bb(SQ_C1) | bb::square_bb(SQ_D1))) &&
            !pos.is_square_attacked(SQ_E1, Them) &&
            !pos.is_square_attacked(SQ_D1, Them) &&
            !pos.is_square_attacked(SQ_C1, Them)) {
            list.push(Move(SQ_E1, SQ_C1, MOVE_QUEEN_CASTLE));
        }
    } else {
        if ((cr & BLACK_OO) &&
            !(occ & (bb::square_bb(SQ_F8) | bb::square_bb(SQ_G8))) &&
            !pos.is_square_attacked(SQ_E8, Them) &&
            !pos.is_square_attacked(SQ_F8, Them) &&
            !pos.is_square_attacked(SQ_G8, Them)) {
            list.push(Move(SQ_E8, SQ_G8, MOVE_KING_CASTLE));
        }
        if ((cr & BLACK_OOO) &&
            !(occ & (bb::square_bb(SQ_B8) | bb::square_bb(SQ_C8) | bb::square_bb(SQ_D8))) &&
            !pos.is_square_attacked(SQ_E8, Them) &&
            !pos.is_square_attacked(SQ_D8, Them) &&
            !pos.is_square_attacked(SQ_C8, Them)) {
            list.push(Move(SQ_E8, SQ_C8, MOVE_QUEEN_CASTLE));
        }
    }
}

template <Color Us, bool CapturesOnly>
void generate_all(const Position& pos, MoveList& list) {
    generate_pawns<Us, CapturesOnly>(pos, list);
    generate_piece_moves<Us, KNIGHT, CapturesOnly>(pos, list);
    generate_piece_moves<Us, BISHOP, CapturesOnly>(pos, list);
    generate_piece_moves<Us, ROOK, CapturesOnly>(pos, list);
    generate_piece_moves<Us, QUEEN, CapturesOnly>(pos, list);
    generate_piece_moves<Us, KING, CapturesOnly>(pos, list);
    if constexpr (!CapturesOnly) {
        generate_castling<Us>(pos, list);
    }
}

} // namespace

void generate_pseudo_legal(const Position& pos, MoveList& list) {
    list.count = 0;
    if (pos.side_to_move() == WHITE) {
        generate_all<WHITE, false>(pos, list);
    } else {
        generate_all<BLACK, false>(pos, list);
    }
}

void generate_pseudo_captures(const Position& pos, MoveList& list) {
    list.count = 0;
    if (pos.side_to_move() == WHITE) {
        generate_all<WHITE, true>(pos, list);
    } else {
        generate_all<BLACK, true>(pos, list);
    }
}

void generate_legal(Position& pos, MoveList& list) {
    MoveList pseudo;
    generate_pseudo_legal(pos, pseudo);
    list.count = 0;
    for (int i = 0; i < pseudo.size(); ++i) {
        if (pos.make_move(pseudo[i])) {
            pos.unmake_move(pseudo[i]);
            list.push(pseudo[i]);
        }
    }
}

} // namespace kestrel::movegen
