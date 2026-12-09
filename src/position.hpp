#pragma once

#include "bitboard.hpp"
#include "types.hpp"

#include <array>
#include <string>
#include <vector>

namespace kestrel {

struct StateInfo {
    Key key = 0;
    uint8_t castling = NO_CASTLING;
    Square ep_square = SQ_NONE;
    int halfmove_clock = 0;
    int plies_from_null = 0;
    Piece captured = NO_PIECE;
};

class Position {
public:
    static inline constexpr const char* STARTPOS_FEN =
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    Position();

    bool set_fen(const std::string& fen);
    std::string to_fen() const;
    std::string pretty() const;

    Color side_to_move() const { return side_; }
    uint8_t castling_rights() const { return castling_; }
    Square ep_square() const { return ep_square_; }
    int halfmove_clock() const { return halfmove_clock_; }
    int fullmove_number() const { return fullmove_; }
    Key key() const { return key_; }

    Piece piece_on(Square sq) const { return mailbox_[sq]; }
    Bitboard pieces(PieceType pt) const { return by_type_[pt]; }
    Bitboard pieces(Color c) const { return by_color_[c]; }
    Bitboard pieces(Color c, PieceType pt) const { return by_color_[c] & by_type_[pt]; }
    Bitboard occupied() const { return by_color_[WHITE] | by_color_[BLACK]; }

    Square king_square(Color c) const {
        return bb::lsb(pieces(c, KING));
    }

    bool has_non_pawn_material(Color c) const {
        return (pieces(c) & ~(pieces(c, PAWN) | pieces(c, KING))) != 0;
    }

    Bitboard attackers_to(Square sq, Bitboard occ) const;
    bool is_square_attacked(Square sq, Color by) const;
    bool in_check() const { return is_square_attacked(king_square(side_), ~side_); }

    // Returns false if move leaves our king in check (and rolls back automatically).
    bool make_move(Move m);
    void unmake_move(Move m);

    void make_null_move();
    void unmake_null_move();

    bool has_legal_moves();
    bool is_draw(int ply);
    bool is_repetition(int ply) const;

    // Parse UCI move string like "e2e4", "e7e8q" against legal moves
    Move parse_uci_move(const std::string& uci_str) const;

private:
    struct EmptyTag {};
    explicit Position(EmptyTag);
    void clear();
    void put_piece(Piece p, Square sq);
    void remove_piece(Square sq);
    void move_piece(Square from, Square to);
    Key compute_key() const;

    std::array<Piece, SQUARE_NB> mailbox_{};
    std::array<Bitboard, PIECE_TYPE_NB> by_type_{};
    std::array<Bitboard, COLOR_NB> by_color_{};

    Color side_ = WHITE;
    uint8_t castling_ = NO_CASTLING;
    Square ep_square_ = SQ_NONE;
    int halfmove_clock_ = 0;
    int plies_from_null_ = 0;
    int fullmove_ = 1;
    Key key_ = 0;

    std::vector<StateInfo> history_;
};

} // namespace kestrel
