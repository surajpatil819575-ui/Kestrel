#include "position.hpp"

#include "movegen.hpp"
#include "zobrist.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace kestrel {

namespace {

constexpr std::array<uint8_t, SQUARE_NB> make_castling_mask() {
    std::array<uint8_t, SQUARE_NB> mask{};
    mask.fill(ALL_CASTLING);
    mask[SQ_A1] &= static_cast<uint8_t>(~WHITE_OOO);
    mask[SQ_E1] &= static_cast<uint8_t>(~WHITE_CASTLING);
    mask[SQ_H1] &= static_cast<uint8_t>(~WHITE_OO);
    mask[SQ_A8] &= static_cast<uint8_t>(~BLACK_OOO);
    mask[SQ_E8] &= static_cast<uint8_t>(~BLACK_CASTLING);
    mask[SQ_H8] &= static_cast<uint8_t>(~BLACK_OO);
    return mask;
}

constexpr std::array<uint8_t, SQUARE_NB> CASTLING_MASK = make_castling_mask();

Piece char_to_piece(char ch) {
    switch (ch) {
        case 'P': return W_PAWN;
        case 'N': return W_KNIGHT;
        case 'B': return W_BISHOP;
        case 'R': return W_ROOK;
        case 'Q': return W_QUEEN;
        case 'K': return W_KING;
        case 'p': return B_PAWN;
        case 'n': return B_KNIGHT;
        case 'b': return B_BISHOP;
        case 'r': return B_ROOK;
        case 'q': return B_QUEEN;
        case 'k': return B_KING;
        default:  return NO_PIECE;
    }
}

char piece_to_char(Piece p) {
    switch (p) {
        case W_PAWN:   return 'P';
        case W_KNIGHT: return 'N';
        case W_BISHOP: return 'B';
        case W_ROOK:   return 'R';
        case W_QUEEN:  return 'Q';
        case W_KING:   return 'K';
        case B_PAWN:   return 'p';
        case B_KNIGHT: return 'n';
        case B_BISHOP: return 'b';
        case B_ROOK:   return 'r';
        case B_QUEEN:  return 'q';
        case B_KING:   return 'k';
        default:       return '.';
    }
}

} // namespace

Position::Position(EmptyTag) {
    mailbox_.fill(NO_PIECE);
    by_type_.fill(0);
    by_color_.fill(0);
    history_.reserve(512);
}

Position::Position() {
    bb::init();
    zobrist::init();
    history_.reserve(512);
    set_fen(STARTPOS_FEN);
}

void Position::clear() {
    mailbox_.fill(NO_PIECE);
    by_type_.fill(0);
    by_color_.fill(0);
    side_ = WHITE;
    castling_ = NO_CASTLING;
    ep_square_ = SQ_NONE;
    halfmove_clock_ = 0;
    plies_from_null_ = 0;
    fullmove_ = 1;
    key_ = 0;
    history_.clear();
}

void Position::put_piece(Piece p, Square sq) {
    const Bitboard b = bb::square_bb(sq);
    mailbox_[sq] = p;
    by_type_[type_of(p)] |= b;
    by_color_[color_of(p)] |= b;
}

void Position::remove_piece(Square sq) {
    const Piece p = mailbox_[sq];
    const Bitboard b = bb::square_bb(sq);
    mailbox_[sq] = NO_PIECE;
    by_type_[type_of(p)] ^= b;
    by_color_[color_of(p)] ^= b;
}

void Position::move_piece(Square from, Square to) {
    const Piece p = mailbox_[from];
    const Bitboard move_bb = bb::square_bb(from) | bb::square_bb(to);
    mailbox_[from] = NO_PIECE;
    mailbox_[to] = p;
    by_type_[type_of(p)] ^= move_bb;
    by_color_[color_of(p)] ^= move_bb;
}

Key Position::compute_key() const {
    Key k = 0;
    for (int s = 0; s < SQUARE_NB; ++s) {
        const Piece p = mailbox_[s];
        if (p != NO_PIECE) {
            k ^= zobrist::PIECE_KEYS[p][s];
        }
    }
    k ^= zobrist::CASTLING_KEYS[castling_];
    if (ep_square_ != SQ_NONE) {
        k ^= zobrist::EP_KEYS[file_of(ep_square_)];
    }
    if (side_ == BLACK) {
        k ^= zobrist::SIDE_KEY;
    }
    return k;
}

bool Position::set_fen(const std::string& fen) {
    std::istringstream ss(fen);
    std::string board_part, side_part, castling_part, ep_part;
    if (!(ss >> board_part >> side_part >> castling_part >> ep_part)) {
        return false;
    }

    int halfmove = 0;
    int fullmove = 1;
    if (ss >> halfmove) {
        if (!(ss >> fullmove)) {
            fullmove = 1;
        }
    }

    Position temp{EmptyTag{}};

    int rank = 7;
    int file = 0;
    for (char ch : board_part) {
        if (ch == '/') {
            if (file != 8 || rank == 0) return false;
            --rank;
            file = 0;
        } else if (ch >= '1' && ch <= '8') {
            file += (ch - '0');
            if (file > 8) return false;
        } else {
            const Piece p = char_to_piece(ch);
            if (p == NO_PIECE || file >= 8 || rank < 0) return false;
            temp.put_piece(p, make_square(file, rank));
            ++file;
        }
    }
    if (rank != 0 || file != 8) return false;

    if (bb::popcount(temp.pieces(WHITE, KING)) != 1 ||
        bb::popcount(temp.pieces(BLACK, KING)) != 1) {
        return false;
    }

    if (side_part == "w") temp.side_ = WHITE;
    else if (side_part == "b") temp.side_ = BLACK;
    else return false;

    temp.castling_ = NO_CASTLING;
    if (castling_part != "-") {
        for (char ch : castling_part) {
            switch (ch) {
                case 'K': temp.castling_ |= WHITE_OO; break;
                case 'Q': temp.castling_ |= WHITE_OOO; break;
                case 'k': temp.castling_ |= BLACK_OO; break;
                case 'q': temp.castling_ |= BLACK_OOO; break;
                default: return false;
            }
        }
    }

    if (ep_part == "-") {
        temp.ep_square_ = SQ_NONE;
    } else {
        temp.ep_square_ = string_to_square(ep_part);
        if (temp.ep_square_ == SQ_NONE) return false;
    }

    temp.halfmove_clock_ = halfmove >= 0 ? halfmove : 0;
    temp.plies_from_null_ = temp.halfmove_clock_;
    temp.fullmove_ = fullmove >= 1 ? fullmove : 1;
    temp.key_ = temp.compute_key();

    *this = std::move(temp);
    return true;
}

std::string Position::to_fen() const {
    std::ostringstream ss;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece p = mailbox_[make_square(file, rank)];
            if (p == NO_PIECE) {
                ++empty;
            } else {
                if (empty > 0) {
                    ss << empty;
                    empty = 0;
                }
                ss << piece_to_char(p);
            }
        }
        if (empty > 0) ss << empty;
        if (rank > 0) ss << '/';
    }

    ss << ' ' << (side_ == WHITE ? 'w' : 'b') << ' ';

    if (castling_ == NO_CASTLING) {
        ss << '-';
    } else {
        if (castling_ & WHITE_OO) ss << 'K';
        if (castling_ & WHITE_OOO) ss << 'Q';
        if (castling_ & BLACK_OO) ss << 'k';
        if (castling_ & BLACK_OOO) ss << 'q';
    }

    ss << ' ' << (ep_square_ == SQ_NONE ? "-" : square_to_string(ep_square_));
    ss << ' ' << halfmove_clock_ << ' ' << fullmove_;
    return ss.str();
}

std::string Position::pretty() const {
    std::ostringstream ss;
    ss << "\n +---+---+---+---+---+---+---+---+\n";
    for (int rank = 7; rank >= 0; --rank) {
        ss << " |";
        for (int file = 0; file < 8; ++file) {
            const Piece p = mailbox_[make_square(file, rank)];
            ss << ' ' << (p == NO_PIECE ? ' ' : piece_to_char(p)) << " |";
        }
        ss << ' ' << (rank + 1) << "\n +---+---+---+---+---+---+---+---+\n";
    }
    ss << "   a   b   c   d   e   f   g   h\n\n";
    ss << "FEN: " << to_fen() << "\n";
    ss << "Key: 0x" << std::hex << key_ << std::dec << "\n";
    return ss.str();
}

Bitboard Position::attackers_to(Square sq, Bitboard occ) const {
    const Bitboard bishop_queens = pieces(BISHOP) | pieces(QUEEN);
    const Bitboard rook_queens = pieces(ROOK) | pieces(QUEEN);

    return (bb::pawn_attacks(BLACK, sq) & pieces(WHITE, PAWN)) |
           (bb::pawn_attacks(WHITE, sq) & pieces(BLACK, PAWN)) |
           (bb::knight_attacks(sq) & pieces(KNIGHT)) |
           (bb::king_attacks(sq) & pieces(KING)) |
           (bb::bishop_attacks(sq, occ) & bishop_queens) |
           (bb::rook_attacks(sq, occ) & rook_queens);
}

bool Position::is_square_attacked(Square sq, Color by) const {
    if (bb::pawn_attacks(~by, sq) & pieces(by, PAWN)) return true;
    if (bb::knight_attacks(sq) & pieces(by, KNIGHT)) return true;
    if (bb::king_attacks(sq) & pieces(by, KING)) return true;

    const Bitboard occ = occupied();
    const Bitboard bishop_queens = pieces(by, BISHOP) | pieces(by, QUEEN);
    if (bb::bishop_attacks(sq, occ) & bishop_queens) return true;

    const Bitboard rook_queens = pieces(by, ROOK) | pieces(by, QUEEN);
    if (bb::rook_attacks(sq, occ) & rook_queens) return true;

    return false;
}

bool Position::make_move(Move m) {
    StateInfo st;
    st.key = key_;
    st.castling = castling_;
    st.ep_square = ep_square_;
    st.halfmove_clock = halfmove_clock_;
    st.plies_from_null = plies_from_null_;
    st.captured = NO_PIECE;

    const Color us = side_;
    const Color them = ~us;
    const Square from = m.from();
    const Square to = m.to();
    const Piece moved = mailbox_[from];
    const MoveFlags flags = m.flags();

    if (ep_square_ != SQ_NONE) {
        key_ ^= zobrist::EP_KEYS[file_of(ep_square_)];
        ep_square_ = SQ_NONE;
    }

    key_ ^= zobrist::CASTLING_KEYS[castling_];

    ++halfmove_clock_;
    ++plies_from_null_;
    if (type_of(moved) == PAWN) {
        halfmove_clock_ = 0;
    }

    if (flags == MOVE_EP_CAPTURE) {
        const Square cap_sq = static_cast<Square>(us == WHITE ? to - 8 : to + 8);
        const Piece cap_pawn = mailbox_[cap_sq];
        st.captured = cap_pawn;
        remove_piece(cap_sq);
        key_ ^= zobrist::PIECE_KEYS[cap_pawn][cap_sq];
        halfmove_clock_ = 0;
    } else if (m.is_capture()) {
        const Piece cap = mailbox_[to];
        st.captured = cap;
        remove_piece(to);
        key_ ^= zobrist::PIECE_KEYS[cap][to];
        halfmove_clock_ = 0;
    }

    // Move the piece
    move_piece(from, to);
    key_ ^= zobrist::PIECE_KEYS[moved][from];
    key_ ^= zobrist::PIECE_KEYS[moved][to];

    if (m.is_promotion()) {
        const Piece promo_piece = make_piece(us, m.promotion_type());
        remove_piece(to);
        put_piece(promo_piece, to);
        key_ ^= zobrist::PIECE_KEYS[moved][to];
        key_ ^= zobrist::PIECE_KEYS[promo_piece][to];
    } else if (flags == MOVE_DOUBLE_PUSH) {
        ep_square_ = static_cast<Square>(us == WHITE ? from + 8 : from - 8);
        key_ ^= zobrist::EP_KEYS[file_of(ep_square_)];
    } else if (flags == MOVE_KING_CASTLE) {
        const Square rook_from = (us == WHITE) ? SQ_H1 : SQ_H8;
        const Square rook_to = (us == WHITE) ? SQ_F1 : SQ_F8;
        const Piece rook = mailbox_[rook_from];
        move_piece(rook_from, rook_to);
        key_ ^= zobrist::PIECE_KEYS[rook][rook_from];
        key_ ^= zobrist::PIECE_KEYS[rook][rook_to];
    } else if (flags == MOVE_QUEEN_CASTLE) {
        const Square rook_from = (us == WHITE) ? SQ_A1 : SQ_A8;
        const Square rook_to = (us == WHITE) ? SQ_D1 : SQ_D8;
        const Piece rook = mailbox_[rook_from];
        move_piece(rook_from, rook_to);
        key_ ^= zobrist::PIECE_KEYS[rook][rook_from];
        key_ ^= zobrist::PIECE_KEYS[rook][rook_to];
    }

    castling_ &= CASTLING_MASK[from] & CASTLING_MASK[to];
    key_ ^= zobrist::CASTLING_KEYS[castling_];

    side_ = them;
    key_ ^= zobrist::SIDE_KEY;
    if (us == BLACK) {
        ++fullmove_;
    }

    history_.push_back(st);

    if (is_square_attacked(king_square(us), them)) {
        unmake_move(m);
        return false;
    }

    return true;
}

void Position::unmake_move(Move m) {
    const StateInfo st = history_.back();
    history_.pop_back();

    side_ = ~side_;
    const Color us = side_;
    if (us == BLACK) {
        --fullmove_;
    }

    const Square from = m.from();
    const Square to = m.to();
    const MoveFlags flags = m.flags();

    if (m.is_promotion()) {
        remove_piece(to);
        put_piece(make_piece(us, PAWN), from);
    } else {
        move_piece(to, from);
    }

    if (flags == MOVE_EP_CAPTURE) {
        const Square cap_sq = static_cast<Square>(us == WHITE ? to - 8 : to + 8);
        put_piece(st.captured, cap_sq);
    } else if (st.captured != NO_PIECE) {
        put_piece(st.captured, to);
    } else if (flags == MOVE_KING_CASTLE) {
        const Square rook_from = (us == WHITE) ? SQ_H1 : SQ_H8;
        const Square rook_to = (us == WHITE) ? SQ_F1 : SQ_F8;
        move_piece(rook_to, rook_from);
    } else if (flags == MOVE_QUEEN_CASTLE) {
        const Square rook_from = (us == WHITE) ? SQ_A1 : SQ_A8;
        const Square rook_to = (us == WHITE) ? SQ_D1 : SQ_D8;
        move_piece(rook_to, rook_from);
    }

    key_ = st.key;
    castling_ = st.castling;
    ep_square_ = st.ep_square;
    halfmove_clock_ = st.halfmove_clock;
    plies_from_null_ = st.plies_from_null;
}

void Position::make_null_move() {
    StateInfo st;
    st.key = key_;
    st.castling = castling_;
    st.ep_square = ep_square_;
    st.halfmove_clock = halfmove_clock_;
    st.plies_from_null = plies_from_null_;
    st.captured = NO_PIECE;
    history_.push_back(st);

    if (ep_square_ != SQ_NONE) {
        key_ ^= zobrist::EP_KEYS[file_of(ep_square_)];
        ep_square_ = SQ_NONE;
    }

    side_ = ~side_;
    key_ ^= zobrist::SIDE_KEY;
    ++halfmove_clock_;
    plies_from_null_ = 0;
}

void Position::unmake_null_move() {
    const StateInfo st = history_.back();
    history_.pop_back();
    side_ = ~side_;
    key_ = st.key;
    castling_ = st.castling;
    ep_square_ = st.ep_square;
    halfmove_clock_ = st.halfmove_clock;
    plies_from_null_ = st.plies_from_null;
}

bool Position::has_legal_moves() {
    MoveList pseudo;
    movegen::generate_pseudo_legal(*this, pseudo);
    for (int i = 0; i < pseudo.size(); ++i) {
        if (make_move(pseudo[i])) {
            unmake_move(pseudo[i]);
            return true;
        }
    }
    return false;
}

bool Position::is_repetition(int ply) const {
    const int limit = std::min({halfmove_clock_, plies_from_null_, static_cast<int>(history_.size())});
    int reps = 0;
    const int n = static_cast<int>(history_.size());
    for (int i = 2; i <= limit; i += 2) {
        if (history_[n - i].key == key_) {
            ++reps;
            // Inside search tree (from root onward, i <= ply), a single repeat counts as a draw;
            // prior to root (i > ply), require 2 previous occurrences (threefold overall).
            if (i <= ply || reps >= 2) {
                return true;
            }
        }
    }
    return false;
}

bool Position::is_draw(int ply) {
    if (halfmove_clock_ >= 100) {
        // Checkmate takes precedence over the fifty-move rule.
        if (!in_check() || has_legal_moves()) {
            return true;
        }
        return false;
    }
    if (is_repetition(ply)) {
        return true;
    }
    // Insufficient material: K vs K, K+N vs K, K+B vs K, K+B vs K+B (same color)
    if (!pieces(PAWN) && !pieces(ROOK) && !pieces(QUEEN)) {
        const int minors = bb::popcount(pieces(KNIGHT) | pieces(BISHOP));
        if (minors <= 1) return true;
        if (minors == 2 && !pieces(KNIGHT)) {
            const Bitboard bishops = pieces(BISHOP);
            constexpr Bitboard LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;
            if ((bishops & LIGHT_SQUARES) == bishops || (bishops & ~LIGHT_SQUARES) == bishops) {
                return true;
            }
        }
    }
    return false;
}

Move Position::parse_uci_move(const std::string& uci_str) const {
    MoveList list;
    movegen::generate_legal(*const_cast<Position*>(this), list);
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].to_uci() == uci_str) {
            return list[i];
        }
    }
    return Move::none();
}

} // namespace kestrel
