#include "perft.hpp"

#include "movegen.hpp"

#include <chrono>
#include <iostream>

namespace kestrel {

uint64_t perft(Position& pos, int depth) {
    if (depth <= 0) return 1;

    MoveList list;
    movegen::generate_pseudo_legal(pos, list);

    if (depth == 1) {
        uint64_t nodes = 0;
        for (int i = 0; i < list.size(); ++i) {
            if (pos.make_move(list[i])) {
                ++nodes;
                pos.unmake_move(list[i]);
            }
        }
        return nodes;
    }

    uint64_t nodes = 0;
    for (int i = 0; i < list.size(); ++i) {
        if (pos.make_move(list[i])) {
            nodes += perft(pos, depth - 1);
            pos.unmake_move(list[i]);
        }
    }
    return nodes;
}

PerftResult perft_timed(Position& pos, int depth, bool divide) {
    const auto start = std::chrono::steady_clock::now();

    uint64_t total = 0;
    if (divide && depth >= 1) {
        MoveList list;
        movegen::generate_legal(pos, list);
        for (int i = 0; i < list.size(); ++i) {
            pos.make_move(list[i]);
            const uint64_t sub = (depth == 1) ? 1 : perft(pos, depth - 1);
            pos.unmake_move(list[i]);
            total += sub;
            std::cout << list[i].to_uci() << ": " << sub << "\n";
        }
    } else {
        total = perft(pos, depth);
    }

    const auto end = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    const uint64_t nps = (ms > 0.001)
        ? static_cast<uint64_t>(static_cast<double>(total) / (ms / 1000.0))
        : total * 1000ULL;

    return PerftResult{total, ms, nps};
}

} // namespace kestrel
