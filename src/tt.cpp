#include "tt.hpp"

#include <algorithm>
#include <bit>

namespace kestrel {

void TranspositionTable::resize_mb(size_t mb) {
    const size_t clamped_mb = std::clamp<size_t>(mb, 1, 2048);
    const size_t bytes = clamped_mb * 1024ULL * 1024ULL;
    size_t count = bytes / sizeof(TTEntry);
    count = std::bit_floor(count);
    if (count < 1024) count = 1024;
    table_.assign(count, TTEntry{});
    mask_ = count - 1;
    generation_ = 0;
}

void TranspositionTable::clear() {
    std::fill(table_.begin(), table_.end(), TTEntry{});
    generation_ = 0;
}

bool TranspositionTable::probe(Key key, TTEntry& out) const {
    const TTEntry& entry = table_[key & mask_];
    if (entry.bound != BOUND_NONE && entry.key == key) {
        out = entry;
        return true;
    }
    return false;
}

void TranspositionTable::store(Key key, int depth, Score score, TTBound bound, Move best_move, int ply) {
    TTEntry& entry = table_[key & mask_];

    // Replace if empty, different search generation, deeper or exact bound
    if (entry.bound == BOUND_NONE ||
        entry.key != key ||
        entry.age != generation_ ||
        depth >= entry.depth ||
        bound == BOUND_EXACT) {
        entry.key = key;
        entry.depth = static_cast<int8_t>(std::clamp(depth, 0, MAX_PLY));
        entry.score = static_cast<int16_t>(score_to_tt(score, ply));
        entry.bound = bound;
        entry.age = generation_;
        if (!best_move.is_none() || entry.key != key) {
            entry.move_raw = best_move.raw();
        }
    }
}

Score TranspositionTable::score_to_tt(Score score, int ply) {
    if (score >= SCORE_MATE_IN_MAX) return score + ply;
    if (score <= -SCORE_MATE_IN_MAX) return score - ply;
    return score;
}

Score TranspositionTable::score_from_tt(Score score, int ply) {
    if (score >= SCORE_MATE_IN_MAX) return score - ply;
    if (score <= -SCORE_MATE_IN_MAX) return score + ply;
    return score;
}

size_t TranspositionTable::hashfull_permille() const {
    const size_t sample = std::min<size_t>(1000, table_.size());
    size_t used = 0;
    for (size_t i = 0; i < sample; ++i) {
        if (table_[i].bound != BOUND_NONE && table_[i].age == generation_) {
            ++used;
        }
    }
    return sample > 0 ? (used * 1000) / sample : 0;
}

} // namespace kestrel
