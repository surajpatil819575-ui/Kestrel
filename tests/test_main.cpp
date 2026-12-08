#include "perft.hpp"
#include "position.hpp"
#include "movegen.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace kestrel;

namespace {

int g_failures = 0;

void check(bool cond, const std::string& name) {
    if (!cond) {
        std::cerr << "[FAIL] " << name << "\n";
        ++g_failures;
    } else {
        std::cout << "[PASS] " << name << "\n";
    }
}

void test_fen_and_zobrist() {
    const std::vector<std::string> fens = {
        Position::STARTPOS_FEN,
        "1r3rk1/pp3ppp/2p1b3/3nNn2/2BPN3/8/PP3PPP/3RR1K1 w - - 6 19",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    };

    for (size_t i = 0; i < fens.size(); ++i) {
        Position pos;
        const bool ok = pos.set_fen(fens[i]);
        check(ok && pos.to_fen() == fens[i], "FEN round-trip #" + std::to_string(i + 1));

        // Verify incremental Zobrist key matches fresh FEN parse after make/unmake
        const Key initial_key = pos.key();
        MoveList legal;
        movegen::generate_legal(pos, legal);
        bool keys_ok = true;
        for (int m = 0; m < legal.size(); ++m) {
            pos.make_move(legal[m]);
            Position fresh;
            fresh.set_fen(pos.to_fen());
            if (fresh.key() != pos.key()) {
                keys_ok = false;
                std::cerr << "  Key mismatch after move " << legal[m].to_uci()
                          << " FEN=" << pos.to_fen() << "\n";
                pos.unmake_move(legal[m]);
                break;
            }
            pos.unmake_move(legal[m]);
            if (pos.key() != initial_key || pos.to_fen() != fens[i]) {
                keys_ok = false;
                std::cerr << "  Restore mismatch after unmake " << legal[m].to_uci() << "\n";
                break;
            }
        }
        check(keys_ok, "Incremental Zobrist & unmake #" + std::to_string(i + 1));
    }

    // Invalid FEN rejection
    Position pos;
    check(!pos.set_fen("invalid fen string"), "Reject invalid FEN");
}

void test_perft_suite() {
    struct PerftCase {
        std::string name;
        std::string fen;
        int depth;
        uint64_t expected;
    };

    const std::vector<PerftCase> cases = {
        {"Startpos D1", Position::STARTPOS_FEN, 1, 20},
        {"Startpos D2", Position::STARTPOS_FEN, 2, 400},
        {"Startpos D3", Position::STARTPOS_FEN, 3, 8902},
        {"Startpos D4", Position::STARTPOS_FEN, 4, 197281},
        {"Startpos D5", Position::STARTPOS_FEN, 5, 4865609},
        {"Kiwipete D1", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 1, 48},
        {"Kiwipete D2", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 2, 2039},
        {"Kiwipete D3", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},
        {"Kiwipete D4", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"Position 3 D3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 3, 2812},
        {"Position 3 D4", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238},
        {"Position 3 D5", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"Position 4 D3", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467},
        {"Position 4 D4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"Position 5 D3", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379},
        {"Position 5 D4", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487},
        {"Position 6 D3", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 3, 89890},
        {"Position 6 D4", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
    };

    Position pos;
    for (const auto& tc : cases) {
        pos.set_fen(tc.fen);
        const PerftResult res = perft_timed(pos, tc.depth, false);
        const bool ok = (res.nodes == tc.expected);
        std::cout << (ok ? "[PASS] " : "[FAIL] ") << tc.name
                  << " -> " << res.nodes << " (expected " << tc.expected << ")"
                  << " [" << res.elapsed_ms << " ms, " << (res.nps / 1000000.0) << " MNPS]\n";
        if (!ok) ++g_failures;
    }
}

} // namespace

int main() {
    test_fen_and_zobrist();
    test_perft_suite();

    if (g_failures > 0) {
        std::cerr << "\n" << g_failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "\nAll tests passed!\n";
    return EXIT_SUCCESS;
}
