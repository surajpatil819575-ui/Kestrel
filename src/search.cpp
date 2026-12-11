#include "search.hpp"

#include "eval.hpp"
#include "movegen.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <sstream>
#include <vector>

namespace kestrel {

namespace {

constexpr int MVV_LVA_VALUES[PIECE_TYPE_NB] = {100, 320, 335, 500, 930, 10000};
constexpr int SEE_VALUES[PIECE_TYPE_NB] = {100, 320, 335, 500, 930, 20000};

constexpr int RFP_MAX_DEPTH = 6;
constexpr Score RFP_MARGIN = 80;
constexpr int FUTILITY_MAX_DEPTH = 3;
constexpr Score FUTILITY_BASE = 100;
constexpr Score FUTILITY_MARGIN = 100;
constexpr Score FUTILITY_NOT_IMPROVING_BONUS = 50;
constexpr Score RFP_IMPROVING_BONUS = 30;

constexpr int LMR_MAX_INDEX = 64;
constexpr double LMR_BASE = 0.75;
constexpr double LMR_DIVISOR = 2.25;
constexpr int LMR_HISTORY_POS_THRESHOLD = 4096;
constexpr int LMR_HISTORY_NEG_THRESHOLD = -4096;

constexpr int HISTORY_MAX = 16384;
constexpr int HISTORY_BONUS_MAX = 1600;

constexpr int ASPIRATION_MIN_DEPTH = 5;
constexpr Score ASPIRATION_DELTA = 16;
constexpr Score ASPIRATION_MAX_DELTA = 1000;
constexpr Score ASPIRATION_WIDEN_OFFSET = 5;

int LMR_TABLE[LMR_MAX_INDEX + 1][LMR_MAX_INDEX + 1]{};

void init_lmr_table() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    for (int d = 1; d <= LMR_MAX_INDEX; ++d) {
        for (int m = 1; m <= LMR_MAX_INDEX; ++m) {
            LMR_TABLE[d][m] = static_cast<int>(
                LMR_BASE + std::log(static_cast<double>(d)) * std::log(static_cast<double>(m)) / LMR_DIVISOR);
        }
    }
}

void update_history(int& entry, int bonus) {
    const int clamped = std::clamp(bonus, -HISTORY_BONUS_MAX, HISTORY_BONUS_MAX);
    entry += clamped - entry * std::abs(clamped) / HISTORY_MAX;
}

int mvv_lva_score(const Position& pos, Move m) {
    if (m.is_en_passant()) {
        return 100 * 16 - 100;
    }
    const Piece victim = pos.piece_on(m.to());
    const Piece attacker = pos.piece_on(m.from());
    const int v_val = (victim != NO_PIECE) ? MVV_LVA_VALUES[type_of(victim)] : 0;
    const int a_val = (attacker != NO_PIECE) ? MVV_LVA_VALUES[type_of(attacker)] : 0;
    int bonus = v_val * 16 - a_val;
    if (m.is_promotion()) {
        bonus += MVV_LVA_VALUES[m.promotion_type()] * 16;
    }
    return bonus;
}

void pick_next_move(MoveList& list, int* scores, int idx) {
    int best_idx = idx;
    int best_score = scores[idx];
    for (int i = idx + 1; i < list.size(); ++i) {
        if (scores[i] > best_score) {
            best_score = scores[i];
            best_idx = i;
        }
    }
    if (best_idx != idx) {
        std::swap(list[idx], list[best_idx]);
        std::swap(scores[idx], scores[best_idx]);
    }
}

void pick_next_move_lazy(const Position& pos, MoveList& list, int* scores, int idx, Move tt_move) {
    while (true) {
        int best_idx = idx;
        int best_score = scores[idx];
        for (int i = idx + 1; i < list.size(); ++i) {
            if (scores[i] > best_score) {
                best_score = scores[i];
                best_idx = i;
            }
        }
        if (best_score >= 950000 && list[best_idx] != tt_move && !see_ge(pos, list[best_idx], 0)) {
            scores[best_idx] -= 2000000;
            continue;
        }
        if (best_idx != idx) {
            std::swap(list[idx], list[best_idx]);
            std::swap(scores[idx], scores[best_idx]);
        }
        break;
    }
}

std::string format_uci_score(Score score) {
    if (score >= SCORE_MATE_IN_MAX) {
        const int plies = SCORE_MATE - score;
        const int moves = (plies + 1) / 2;
        return "mate " + std::to_string(moves);
    }
    if (score <= -SCORE_MATE_IN_MAX) {
        const int plies = SCORE_MATE + score;
        const int moves = (plies + 1) / 2;
        return "mate -" + std::to_string(moves);
    }
    return "cp " + std::to_string(score);
}

#ifdef KESTREL_STATS
#define STATS_INC(field) (++stats_.field)
#else
#define STATS_INC(field) ((void)0)
#endif

} // namespace

Searcher::Searcher() {
    init_lmr_table();
}

int64_t Searcher::elapsed_ms() const {
    const auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time_).count();
}

bool Searcher::check_stop() {
    if (stopped_.load(std::memory_order_relaxed)) return true;
    if ((nodes_ & 2047ULL) == 0) {
        if (max_nodes_ > 0 && static_cast<int64_t>(nodes_) >= max_nodes_) {
            stopped_.store(true, std::memory_order_relaxed);
            return true;
        }
        if (hard_limit_ms_ >= 0 && elapsed_ms() >= hard_limit_ms_) {
            stopped_.store(true, std::memory_order_relaxed);
            return true;
        }
    }
    return false;
}

void Searcher::score_moves(const Position& pos, const MoveList& list, int ply, Move tt_move, int* scores) const {
    const Color us = pos.side_to_move();
    for (int i = 0; i < list.size(); ++i) {
        const Move m = list[i];
        if (m == tt_move) {
            scores[i] = 2000000;
        } else if (m.is_capture() || m.is_promotion()) {
            scores[i] = 1000000 + mvv_lva_score(pos, m);
        } else if (m == killers_[ply][0]) {
            scores[i] = 900000;
        } else if (m == killers_[ply][1]) {
            scores[i] = 800000;
        } else {
            scores[i] = history_[us][m.from()][m.to()];
        }
    }
}

Score Searcher::quiescence(Position& pos, int ply, Score alpha, Score beta) {
    if (check_stop()) return SCORE_ZERO;

    ++nodes_;
    STATS_INC(nodes);
    STATS_INC(qnodes);

    if (ply >= MAX_PLY - 1) {
        return eval::evaluate(pos);
    }

    const Score stand_pat = eval::evaluate(pos);
    if (stand_pat >= beta) {
        return beta;
    }
    if (stand_pat > alpha) {
        alpha = stand_pat;
    }

    // Delta pruning guard (skip if even capturing a queen cannot reach alpha)
    constexpr Score DELTA_MARGIN = 1100;
    if (stand_pat + DELTA_MARGIN < alpha) {
        return alpha;
    }

    const bool in_check = pos.in_check();

    MoveList list;
    movegen::generate_pseudo_captures(pos, list);
    int scores[MAX_MOVES];
    for (int i = 0; i < list.size(); ++i) {
        scores[i] = mvv_lva_score(pos, list[i]);
    }

    for (int i = 0; i < list.size(); ++i) {
        pick_next_move(list, scores, i);
        const Move m = list[i];

        // Lazily skip losing non-promotion captures (SEE < 0) when not in check
        if (!in_check && m.is_capture() && !m.is_promotion() && !see_ge(pos, m, 0)) {
            continue;
        }

        if (!pos.make_move(m)) continue;
        const Score score = -quiescence(pos, ply + 1, -beta, -alpha);
        pos.unmake_move(m);

        if (stopped_.load(std::memory_order_relaxed)) return SCORE_ZERO;

        if (score >= beta) {
            return beta;
        }
        if (score > alpha) {
            alpha = score;
        }
    }

    return alpha;
}

Score Searcher::negamax(Position& pos, int depth, int ply, Score alpha, Score beta, bool can_null) {
    if (ply >= MAX_PLY) {
        return eval::evaluate(pos);
    }

    pv_length_[ply] = ply;

    if (ply > 0 && pos.is_draw(ply)) {
        return SCORE_ZERO;
    }

    if (check_stop()) return SCORE_ZERO;

    const bool in_check = pos.in_check();
    if (in_check && depth < MAX_PLY - 1) {
        ++depth;
    }

    if (depth <= 0) {
        return quiescence(pos, ply, alpha, beta);
    }

    ++nodes_;
    STATS_INC(nodes);

    const bool is_pv = (beta - alpha > 1);
    const Score orig_alpha = alpha;

    // Mate distance pruning
    alpha = std::max(alpha, -SCORE_MATE + ply);
    beta = std::min(beta, SCORE_MATE - ply - 1);
    if (alpha >= beta) {
        return alpha;
    }

    // Probe transposition table
    TTEntry tt_entry;
    Move tt_move = Move::none();
    STATS_INC(tt_probes);
    if (tt_.probe(pos.key(), tt_entry)) {
        STATS_INC(tt_hits);
        tt_move = Move(tt_entry.move_raw);
        if (!is_pv && tt_entry.depth >= depth) {
            const Score tt_score = TranspositionTable::score_from_tt(tt_entry.score, ply);
            if (tt_entry.bound == BOUND_EXACT ||
                (tt_entry.bound == BOUND_LOWER && tt_score >= beta) ||
                (tt_entry.bound == BOUND_UPPER && tt_score <= alpha)) {
                STATS_INC(tt_cutoffs);
                return tt_score;
            }
        }
    }

    // Static evaluation, improving flag, Reverse Futility Pruning & Null Move Pruning
    const Score static_eval = in_check ? SCORE_NONE : eval::evaluate(pos);
    static_evals_[ply] = static_eval;

    bool improving = false;
    if (!in_check) {
        if (ply >= 2 && static_evals_[ply - 2] != SCORE_NONE) {
            improving = (static_eval > static_evals_[ply - 2]);
        } else if (ply >= 4 && static_evals_[ply - 4] != SCORE_NONE) {
            improving = (static_eval > static_evals_[ply - 4]);
        } else {
            improving = true;
        }
    }

    if (!is_pv && !in_check && depth <= RFP_MAX_DEPTH &&
        std::abs(beta) < SCORE_MATE_IN_MAX &&
        static_eval - RFP_MARGIN * depth + (improving ? RFP_IMPROVING_BONUS : 0) >= beta) {
        return static_eval;
    }

    if (can_null && !is_pv && !in_check && depth >= 3 &&
        pos.has_non_pawn_material(pos.side_to_move()) && static_eval >= beta) {
        STATS_INC(nmp_attempts);
        const int R = 2 + (depth >= 6 ? 1 : 0);
        pos.make_null_move();
        const Score null_score = -negamax(pos, depth - 1 - R, ply + 1, -beta, -beta + 1, false);
        pos.unmake_null_move();

        if (stopped_.load(std::memory_order_relaxed)) return SCORE_ZERO;

        if (null_score >= beta) {
            STATS_INC(nmp_cutoffs);
            return (null_score >= SCORE_MATE_IN_MAX) ? beta : null_score;
        }
    }

    MoveList list;
    movegen::generate_pseudo_legal(pos, list);
    int scores[MAX_MOVES];
    score_moves(pos, list, ply, tt_move, scores);

    const Score futility_alpha = alpha + (improving ? 0 : FUTILITY_NOT_IMPROVING_BONUS);
    const bool can_futility_prune = !is_pv && !in_check &&
        depth <= FUTILITY_MAX_DEPTH &&
        std::abs(alpha) < SCORE_MATE_IN_MAX &&
        static_eval + FUTILITY_BASE + FUTILITY_MARGIN * depth <= futility_alpha;

    const Color us = pos.side_to_move();
    int legal_moves = 0;
    int searched_moves = 0;
    Move quiet_moves[MAX_MOVES]{};
    int quiet_count = 0;
    Move best_move = Move::none();
    Score best_score = -SCORE_INF;

    for (int i = 0; i < list.size(); ++i) {
        pick_next_move_lazy(pos, list, scores, i, tt_move);
        const Move m = list[i];

        if (!pos.make_move(m)) continue;
        ++legal_moves;

        const bool is_quiet = !m.is_capture() && !m.is_promotion();
        const bool gives_check = pos.in_check();

        if (can_futility_prune &&
            searched_moves > 0 &&
            is_quiet &&
            !gives_check &&
            m != tt_move &&
            m != killers_[ply][0] &&
            m != killers_[ply][1]) {
            pos.unmake_move(m);
            continue;
        }

        ++searched_moves;
        Score score = 0;

        if (searched_moves == 1) {
            score = -negamax(pos, depth - 1, ply + 1, -beta, -alpha, true);
        } else {
            // Late Move Reductions (LMR)
            int reduction = 0;
            if (!is_pv && !in_check && !gives_check && is_quiet && depth >= 3 && legal_moves >= 4 &&
                m != tt_move && m != killers_[ply][0] && m != killers_[ply][1]) {
                reduction = LMR_TABLE[std::min(depth, LMR_MAX_INDEX)][std::min(legal_moves, LMR_MAX_INDEX)];
                if (is_pv) {
                    --reduction;
                }
                if (!improving) {
                    ++reduction;
                }
                const int hist = history_[us][m.from()][m.to()];
                if (hist >= LMR_HISTORY_POS_THRESHOLD) {
                    --reduction;
                } else if (hist <= LMR_HISTORY_NEG_THRESHOLD) {
                    ++reduction;
                }
                const int reduced_depth = std::clamp(depth - 1 - reduction, 1, depth - 1);
                reduction = (depth - 1) - reduced_depth;
                if (reduction > 0) {
                    STATS_INC(lmr_reductions);
                }
            }

            score = -negamax(pos, depth - 1 - reduction, ply + 1, -alpha - 1, -alpha, true);
            if (reduction > 0 && score > alpha) {
                STATS_INC(lmr_researches);
                score = -negamax(pos, depth - 1, ply + 1, -alpha - 1, -alpha, true);
            }
            if (is_pv && score > alpha && score < beta) {
                score = -negamax(pos, depth - 1, ply + 1, -beta, -alpha, true);
            }
        }

        pos.unmake_move(m);

        if (stopped_.load(std::memory_order_relaxed)) return SCORE_ZERO;

        if (score > best_score) {
            best_score = score;
            best_move = m;

            if (score > alpha) {
                alpha = score;

                // Update PV
                pv_table_[ply][ply] = m;
                for (int next_ply = ply + 1; next_ply < pv_length_[ply + 1]; ++next_ply) {
                    pv_table_[ply][next_ply] = pv_table_[ply + 1][next_ply];
                }
                pv_length_[ply] = pv_length_[ply + 1];

                if (alpha >= beta) {
                    STATS_INC(beta_cutoffs);
                    if (legal_moves == 1) {
                        STATS_INC(first_move_cutoffs);
                    }
                    if (is_quiet) {
                        if (killers_[ply][0] != m) {
                            killers_[ply][1] = killers_[ply][0];
                            killers_[ply][0] = m;
                        }
                        const int bonus = std::min(depth * depth, HISTORY_BONUS_MAX);
                        update_history(history_[us][m.from()][m.to()], bonus);
                        for (int q = 0; q < quiet_count; ++q) {
                            const Move qm = quiet_moves[q];
                            update_history(history_[us][qm.from()][qm.to()], -bonus);
                        }
                    }
                    break;
                }
            }
        }

        if (is_quiet) {
            quiet_moves[quiet_count++] = m;
        }
    }

    if (legal_moves == 0) {
        return in_check ? (-SCORE_MATE + ply) : SCORE_ZERO;
    }

    const TTBound bound = (best_score >= beta) ? BOUND_LOWER
                        : (best_score > orig_alpha) ? BOUND_EXACT
                                                    : BOUND_UPPER;
    tt_.store(pos.key(), depth, best_score, bound, best_move, ply);

    return best_score;
}

SearchResult Searcher::search(Position& pos, const SearchLimits& limits, bool silent) {
    stopped_.store(false, std::memory_order_relaxed);
    start_time_ = std::chrono::steady_clock::now();
    nodes_ = 0;
    stats_.reset();
    tt_.new_search();

    std::memset(killers_, 0, sizeof(killers_));
    std::fill(std::begin(static_evals_), std::end(static_evals_), SCORE_NONE);
    // Age history table rather than wiping completely
    for (int c = 0; c < COLOR_NB; ++c) {
        for (int f = 0; f < SQUARE_NB; ++f) {
            for (int t = 0; t < SQUARE_NB; ++t) {
                history_[c][f][t] /= 2;
            }
        }
    }

    max_nodes_ = limits.max_nodes;
    soft_limit_ms_ = -1;
    hard_limit_ms_ = -1;

    if (!limits.infinite) {
        if (limits.movetime_ms > 0) {
            hard_limit_ms_ = std::max<int64_t>(1, limits.movetime_ms - 10);
            soft_limit_ms_ = hard_limit_ms_;
        } else if (limits.time_ms[pos.side_to_move()] >= 0) {
            const Color us = pos.side_to_move();
            const int64_t rem = limits.time_ms[us];
            const int64_t inc = limits.inc_ms[us];
            const int mtg = (limits.movestogo > 0) ? limits.movestogo : 25;
            const int64_t alloc = rem / mtg + (inc * 3) / 4;
            const int64_t overhead = 15;
            hard_limit_ms_ = std::max<int64_t>(1, std::min(rem - overhead, alloc * 2));
            soft_limit_ms_ = std::max<int64_t>(1, std::min(hard_limit_ms_, alloc));
            if (rem <= overhead) {
                hard_limit_ms_ = 5;
                soft_limit_ms_ = 5;
            }
        }
    }

    // Fallback legal move so we never return 0000 in a legal position
    MoveList root_legal;
    movegen::generate_legal(pos, root_legal);
    if (root_legal.empty()) {
        return SearchResult{};
    }

    SearchResult best{};
    best.best_move = root_legal[0];

    const int max_depth = std::clamp(limits.max_depth, 1, MAX_PLY - 1);
    Score prev_score = 0;

    for (int depth = 1; depth <= max_depth; ++depth) {
        Score delta = ASPIRATION_DELTA;
        Score alpha = -SCORE_INF;
        Score beta = SCORE_INF;
        if (depth >= ASPIRATION_MIN_DEPTH && std::abs(prev_score) < SCORE_MATE_IN_MAX) {
            alpha = std::max(prev_score - delta, -SCORE_INF);
            beta = std::min(prev_score + delta, SCORE_INF);
        }

        Score score = 0;
        while (true) {
            score = negamax(pos, depth, 0, alpha, beta, true);

            if (stopped_.load(std::memory_order_relaxed)) {
                break;
            }

            if (score >= beta && pv_length_[0] > 0 && !pv_table_[0][0].is_none()) {
                best.best_move = pv_table_[0][0];
            }

            if (score <= alpha) {
                beta = (alpha + beta) / 2;
                alpha = std::max(score - delta, -SCORE_INF);
            } else if (score >= beta) {
                beta = std::min(score + delta, SCORE_INF);
            } else {
                break;
            }

            delta += delta / 2 + ASPIRATION_WIDEN_OFFSET;
            if (delta > ASPIRATION_MAX_DELTA || std::abs(score) >= SCORE_MATE_IN_MAX) {
                alpha = -SCORE_INF;
                beta = SCORE_INF;
            }
        }

        if (stopped_.load(std::memory_order_relaxed) && depth > 1) {
            break;
        }

        prev_score = score;
        best.depth = depth;
        best.score = score;
        best.nodes = nodes_;
        best.elapsed_ms = static_cast<double>(elapsed_ms());
        if (pv_length_[0] > 0 && !pv_table_[0][0].is_none()) {
            best.best_move = pv_table_[0][0];
        }

        if (!silent) {
            const int64_t ms = std::max<int64_t>(1, elapsed_ms());
            const uint64_t nps = (nodes_ * 1000ULL) / static_cast<uint64_t>(ms);
            std::ostringstream info;
            info << "info depth " << depth
                 << " score " << format_uci_score(score)
                 << " nodes " << nodes_
                 << " nps " << nps
                 << " hashfull " << tt_.hashfull_permille()
                 << " time " << elapsed_ms()
                 << " pv";
            for (int i = 0; i < pv_length_[0]; ++i) {
                info << ' ' << pv_table_[0][i].to_uci();
            }
            std::cout << info.str() << std::endl;
        }

        if (soft_limit_ms_ >= 0 && elapsed_ms() >= soft_limit_ms_) {
            break;
        }
        if (max_nodes_ > 0 && static_cast<int64_t>(nodes_) >= max_nodes_) {
            break;
        }
    }

#ifdef KESTREL_STATS
    if (!silent) {
        const double tt_hit_pct = stats_.tt_probes > 0
            ? (100.0 * static_cast<double>(stats_.tt_hits) / static_cast<double>(stats_.tt_probes))
            : 0.0;
        const double first_cut_pct = stats_.beta_cutoffs > 0
            ? (100.0 * static_cast<double>(stats_.first_move_cutoffs) / static_cast<double>(stats_.beta_cutoffs))
            : 0.0;
        std::cout << "info string stats"
                  << " qnodes=" << stats_.qnodes
                  << " tt_hit%=" << tt_hit_pct
                  << " tt_cut=" << stats_.tt_cutoffs
                  << " first_cut%=" << first_cut_pct
                  << " nmp=" << stats_.nmp_cutoffs << "/" << stats_.nmp_attempts
                  << " lmr=" << stats_.lmr_researches << "/" << stats_.lmr_reductions
                  << std::endl;
    }
#endif

    best.nodes = nodes_;
    best.elapsed_ms = static_cast<double>(elapsed_ms());
    return best;
}

void Searcher::run_bench(int depth) {
    const std::vector<std::string> bench_fens = {
        Position::STARTPOS_FEN,
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "1r3rk1/pp3ppp/2p1b3/3nNn2/2BPN3/8/PP3PPP/3RR1K1 w - - 6 19",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1"
    };

    const auto total_start = std::chrono::steady_clock::now();
    uint64_t total_nodes = 0;

    SearchLimits limits;
    limits.max_depth = depth;

    for (size_t i = 0; i < bench_fens.size(); ++i) {
        Position pos;
        pos.set_fen(bench_fens[i]);
        clear_tt();
        const SearchResult res = search(pos, limits, true);
        total_nodes += res.nodes;
        std::cout << "Position " << (i + 1) << "/" << bench_fens.size()
                  << ": best=" << res.best_move.to_uci()
                  << " score=" << res.score
                  << " nodes=" << res.nodes << "\n";
    }

    const auto total_end = std::chrono::steady_clock::now();
    const double ms = std::max(1.0, std::chrono::duration<double, std::milli>(total_end - total_start).count());
    const uint64_t nps = static_cast<uint64_t>(static_cast<double>(total_nodes) / (ms / 1000.0));

    std::cout << "===========================\n"
              << "Total time (ms) : " << static_cast<int64_t>(ms) << "\n"
              << "Nodes searched  : " << total_nodes << "\n"
              << "Nodes/second    : " << nps << "\n";
}

bool see_ge(const Position& pos, Move move, int threshold) {
    if (move.is_none() || move.is_castling() || (!move.is_capture() && !move.is_promotion())) {
        return 0 >= threshold;
    }

    const Square from = move.from();
    const Square to = move.to();
    const Piece moved_piece = pos.piece_on(from);
    if (moved_piece == NO_PIECE) {
        return 0 >= threshold;
    }

    const Color us = pos.side_to_move();
    int captured_val = 0;
    if (move.is_en_passant()) {
        captured_val = SEE_VALUES[PAWN];
    } else if (move.is_capture()) {
        const Piece cap = pos.piece_on(to);
        if (cap != NO_PIECE) {
            captured_val = SEE_VALUES[type_of(cap)];
        }
    }

    int swap = captured_val - threshold;
    if (move.is_promotion()) {
        swap += SEE_VALUES[move.promotion_type()] - SEE_VALUES[PAWN];
    }
    if (swap < 0) {
        return false;
    }

    const int moved_val = move.is_promotion()
        ? SEE_VALUES[move.promotion_type()]
        : SEE_VALUES[type_of(moved_piece)];
    swap = moved_val - swap;
    if (swap <= 0) {
        return true;
    }

    Bitboard occ = (pos.occupied() ^ bb::square_bb(from)) & ~bb::square_bb(to);
    if (move.is_en_passant()) {
        const Square cap_sq = static_cast<Square>(us == WHITE ? to - 8 : to + 8);
        occ ^= bb::square_bb(cap_sq);
    }

    const Bitboard diag_sliders = pos.pieces(BISHOP) | pos.pieces(QUEEN);
    const Bitboard ortho_sliders = pos.pieces(ROOK) | pos.pieces(QUEEN);
    Bitboard attackers = pos.attackers_to(to, occ);

    int res = 1;
    Color stm = us;

    while (true) {
        stm = ~stm;
        attackers &= occ;

        const Bitboard stm_attackers = attackers & pos.pieces(stm);
        if (!stm_attackers) {
            break;
        }

        // Find least valuable attacker for stm
        PieceType pt = PAWN;
        Bitboard bb_att = 0;
        for (int p = PAWN; p <= KING; ++p) {
            pt = static_cast<PieceType>(p);
            bb_att = stm_attackers & pos.pieces(stm, pt);
            if (bb_att) {
                break;
            }
        }

        // King may only recapture if the opponent has no remaining attackers on `to`
        if (pt == KING && (attackers & pos.pieces(~stm))) {
            break;
        }

        res ^= 1;
        swap = SEE_VALUES[pt] - swap;
        if (swap < res) {
            break;
        }

        // Remove the attacker from occupancy and uncover any x-ray slider behind it
        const Square att_sq = bb::lsb(bb_att);
        occ ^= bb::square_bb(att_sq);

        if (pt == PAWN || pt == BISHOP || pt == QUEEN) {
            attackers |= bb::bishop_attacks(to, occ) & diag_sliders;
        }
        if (pt == ROOK || pt == QUEEN) {
            attackers |= bb::rook_attacks(to, occ) & ortho_sliders;
        }
    }

    return res != 0;
}

int see(const Position& pos, Move move) {
    int lo = -25000;
    int hi = 25000;
    while (lo < hi) {
        const int mid = lo + (hi - lo + 1) / 2;
        if (see_ge(pos, move, mid)) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

} // namespace kestrel
