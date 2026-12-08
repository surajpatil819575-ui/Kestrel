#pragma once

#include "types.hpp"

namespace kestrel::zobrist {

extern Key PIECE_KEYS[PIECE_NB][SQUARE_NB];
extern Key CASTLING_KEYS[16];
extern Key EP_KEYS[8];
extern Key SIDE_KEY;

void init();

} // namespace kestrel::zobrist
