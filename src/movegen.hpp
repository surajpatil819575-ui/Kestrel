#pragma once

#include "position.hpp"
#include "types.hpp"

namespace kestrel {

struct MoveList {
    Move moves[MAX_MOVES]{};
    int count = 0;

    void push(Move m) { moves[count++] = m; }
    int size() const { return count; }
    bool empty() const { return count == 0; }
    Move operator[](int idx) const { return moves[idx]; }
    Move& operator[](int idx) { return moves[idx]; }

    Move* begin() { return moves; }
    Move* end() { return moves + count; }
    const Move* begin() const { return moves; }
    const Move* end() const { return moves + count; }
};

namespace movegen {

void generate_pseudo_legal(const Position& pos, MoveList& list);
void generate_pseudo_captures(const Position& pos, MoveList& list);
void generate_legal(Position& pos, MoveList& list);

} // namespace movegen

} // namespace kestrel
