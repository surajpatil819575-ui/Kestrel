#include "zobrist.hpp"

namespace kestrel::zobrist {

Key PIECE_KEYS[PIECE_NB][SQUARE_NB];
Key CASTLING_KEYS[16];
Key EP_KEYS[8];
Key SIDE_KEY;

namespace {

uint64_t splitmix64(uint64_t& state) {
    uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

} // namespace

void init() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    uint64_t seed = 0x546F66696B734350ULL;
    for (int p = 0; p < PIECE_NB; ++p) {
        for (int sq = 0; sq < SQUARE_NB; ++sq) {
            PIECE_KEYS[p][sq] = splitmix64(seed);
        }
    }
    for (int cr = 0; cr < 16; ++cr) {
        CASTLING_KEYS[cr] = splitmix64(seed);
    }
    for (int f = 0; f < 8; ++f) {
        EP_KEYS[f] = splitmix64(seed);
    }
    SIDE_KEY = splitmix64(seed);
}

} // namespace kestrel::zobrist
