#pragma once

#include "position.hpp"

#include <cstdint>

namespace kestrel {

struct PerftResult {
    uint64_t nodes = 0;
    double elapsed_ms = 0.0;
    uint64_t nps = 0;
};

uint64_t perft(Position& pos, int depth);
PerftResult perft_timed(Position& pos, int depth, bool divide = false);

} // namespace kestrel
