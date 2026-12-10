#pragma once

#include "movegen.hpp"
#include "position.hpp"
#include "tt.hpp"
#include "types.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>

namespace kestrel {

struct SearchLimits {
    int max_depth = MAX_PLY - 1;
    int64_t max_nodes = -1;
    int64_t movetime_ms = -1;
    int64_t time_ms[COLOR_NB] = {-1, -1};
    int64_t inc_ms[COLOR_NB] = {0, 0};
    int movestogo = 0;
    bool infinite = false;
};

struct SearchStats {
    uint64_t nodes = 0;
    uint64_t qnodes = 0;
    uint64_t tt_probes = 0;
    uint64_t tt_hits = 0;
    uint64_t tt_cutoffs = 0;
    uint64_t beta_cutoffs = 0;
    uint64_t first_move_cutoffs = 0;
    uint64_t nmp_attempts = 0;
    uint64_t nmp_cutoffs = 0;
    uint64_t lmr_reductions = 0;
    uint64_t lmr_researches = 0;

    void reset() { *this = SearchStats{}; }
};

struct SearchResult {
    Move best_move = Move::none();
    Score score = 0;
    int depth = 0;
    uint64_t nodes = 0;
    double elapsed_ms = 0.0;
};

class Searcher {
public:
    Searcher();

    void set_hash_mb(size_t mb) { tt_.resize_mb(mb); }
    void clear_tt() { tt_.clear(); }
    void stop() { stopped_.store(true, std::memory_order_relaxed); }

    SearchResult search(Position& pos, const SearchLimits& limits, bool silent = false);
    const SearchStats& stats() const { return stats_; }

    // Standard multi-position benchmark for CI / NPS verification
    void run_bench(int depth = 9);

private:
    Score negamax(Position& pos, int depth, int ply, Score alpha, Score beta, bool can_null);
    Score quiescence(Position& pos, int ply, Score alpha, Score beta);
    void score_moves(const Position& pos, const MoveList& list, int ply, Move tt_move, int* scores) const;
    bool check_stop();
    int64_t elapsed_ms() const;

    TranspositionTable tt_;
    std::atomic<bool> stopped_{false};

    std::chrono::steady_clock::time_point start_time_;
    int64_t soft_limit_ms_ = -1;
    int64_t hard_limit_ms_ = -1;
    int64_t max_nodes_ = -1;
    uint64_t nodes_ = 0;

    Move killers_[MAX_PLY][2]{};
    int history_[COLOR_NB][SQUARE_NB][SQUARE_NB]{};
    Score static_evals_[MAX_PLY + 4]{};

    Move pv_table_[MAX_PLY][MAX_PLY]{};
    int pv_length_[MAX_PLY]{};

    SearchStats stats_{};
};

bool see_ge(const Position& pos, Move move, int threshold);
int see(const Position& pos, Move move);

} // namespace kestrel
