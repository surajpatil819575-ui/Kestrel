#pragma once

#include "types.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kestrel {

enum TTBound : uint8_t {
    BOUND_NONE = 0,
    BOUND_UPPER = 1,
    BOUND_LOWER = 2,
    BOUND_EXACT = 3
};

struct TTEntry {
    Key key = 0;
    int16_t score = 0;
    uint16_t move_raw = 0;
    int8_t depth = 0;
    uint8_t bound = BOUND_NONE;
    uint8_t age = 0;
};

class TranspositionTable {
public:
    TranspositionTable() { resize_mb(16); }

    void resize_mb(size_t mb);
    void clear();
    void new_search() { ++generation_; }

    bool probe(Key key, TTEntry& out) const;
    void store(Key key, int depth, Score score, TTBound bound, Move best_move, int ply);

    static Score score_to_tt(Score score, int ply);
    static Score score_from_tt(Score score, int ply);

    size_t hashfull_permille() const;

private:
    std::vector<TTEntry> table_;
    size_t mask_ = 0;
    uint8_t generation_ = 0;
};

} // namespace kestrel
