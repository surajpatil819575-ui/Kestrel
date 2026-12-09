#include "perft.hpp"
#include "position.hpp"
#include "movegen.hpp"
#include "search.hpp"
#include "uci.hpp"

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

void test_see() {
    Position pos;

    // 1. Simple winning capture: White pawn on e4 takes undefended Black knight on d5.
    //    Black knight = 320, undefended -> expected SEE = +320.
    pos.set_fen("4k3/8/8/3n4/4P3/8/8/4K3 w - - 0 1");
    Move m = pos.parse_uci_move("e4d5");
    check(!m.is_none() && see(pos, m) == 320 && see_ge(pos, m, 320) && !see_ge(pos, m, 321),
          "SEE simple winning capture (PxN = 320)");

    // 2. Equal trade: White Nc3 takes Black Nd5 defended by Black pawn on c6.
    //    +320 (Nd5) - 320 (Nc3) = 0 -> expected SEE = 0.
    pos.set_fen("4k3/8/2p5/3n4/8/2N5/8/4K3 w - - 0 1");
    m = pos.parse_uci_move("c3d5");
    check(!m.is_none() && see(pos, m) == 0 && see_ge(pos, m, 0) && !see_ge(pos, m, 1),
          "SEE equal trade (NxN defended by P = 0)");

    // 3. Losing capture of defended pawn by queen: Qd3 takes d5 pawn defended by c6 pawn.
    //    +100 (Pd5) - 930 (Qd3) = -830 -> expected SEE = -830.
    pos.set_fen("4k3/8/2p5/3p4/8/3Q4/8/4K3 w - - 0 1");
    m = pos.parse_uci_move("d3d5");
    check(!m.is_none() && see(pos, m) == -830 && !see_ge(pos, m, 0) && see_ge(pos, m, -830) && !see_ge(pos, m, -829),
          "SEE losing queen capture (QxP defended by P = -830)");

    // 4a. Capture with x-ray battery (winning): Rd3 takes Nd5, Rd2 x-rays behind Rd3, Black Rd8 defends.
    //     +320 (Nd5) - 500 (Rd3) + 500 (Rd8) = +320 -> expected SEE = +320.
    pos.set_fen("3rk3/8/8/3n4/8/3R4/3R4/4K3 w - - 0 1");
    m = pos.parse_uci_move("d3d5");
    check(!m.is_none() && see(pos, m) == 320 && see_ge(pos, m, 320) && !see_ge(pos, m, 321),
          "SEE x-ray battery winning (Rd2+Rd3 vs Rd8 = 320)");

    // 4b. Capture with enemy x-ray battery (losing, full trade): Rd3 takes Nd5 (+320),
    //     Black Rd7 takes Rd3 (-500, uncovering Rd8), White Bg2 takes Rd7 (+500),
    //     Black Rd8 takes Bg2 (-335). Net = +320 - 500 + 500 - 335 = -15 -> expected SEE = -15.
    pos.set_fen("3rk3/3r4/8/3n4/8/3R4/6B1/4K3 w - - 0 1");
    m = pos.parse_uci_move("d3d5");
    check(!m.is_none() && see(pos, m) == -15 && !see_ge(pos, m, 0) && see_ge(pos, m, -15) && !see_ge(pos, m, -14),
          "SEE x-ray battery losing full trade (Rd3+Bg2 vs Rd7+Rd8 = -15)");

    // 4c. Capture with enemy x-ray battery (White declines final recapture):
    //     Rd3 takes Nd5 (+320), Black Rd7 takes Rd3 (-500, uncovering Rd8).
    //     White Qb3 could recapture Rd7 (+500), but Rd8 would take Qb3 (-930, net -610),
    //     so White stops after Rd7xd5 -> expected SEE = -180.
    pos.set_fen("3rk3/3r4/8/3n4/8/1Q1R4/8/4K3 w - - 0 1");
    m = pos.parse_uci_move("d3d5");
    check(!m.is_none() && see(pos, m) == -180 && !see_ge(pos, m, 0) && see_ge(pos, m, -180) && !see_ge(pos, m, -179),
          "SEE x-ray battery losing stop early (Rd3+Qb3 vs Rd7+Rd8 = -180)");

    // 5a. En passant capture (undefended): d5xc6 ep captures Black pawn on c5.
    //     +100 (Pc5), no attackers on c6 -> expected SEE = +100.
    pos.set_fen("4k3/8/8/2pP4/8/8/8/4K3 w - c6 0 1");
    m = pos.parse_uci_move("d5c6");
    check(!m.is_none() && see(pos, m) == 100 && see_ge(pos, m, 100) && !see_ge(pos, m, 101),
          "SEE en passant undefended (= 100)");

    // 5b. En passant capture uncovering enemy rook along c-file:
    //     Removing c5 pawn uncovers Rc8 attacking c6 -> +100 (Pc5) - 100 (Pd5) = 0.
    pos.set_fen("2r1k3/8/8/2pP4/8/8/8/4K3 w - c6 0 1");
    m = pos.parse_uci_move("d5c6");
    check(!m.is_none() && see(pos, m) == 0 && see_ge(pos, m, 0) && !see_ge(pos, m, 1),
          "SEE en passant uncovered rook x-ray (= 0)");

    // 6. Promotion capture: e7xd8=Q captures Black Rd8, defended by Black Ke8.
    //    +500 (Rd8) + 830 (promo Q - P) - 930 (Ke8xQd8) = +400 -> expected SEE = +400.
    pos.set_fen("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1");
    m = pos.parse_uci_move("e7d8q");
    check(!m.is_none() && see(pos, m) == 400 && see_ge(pos, m, 400) && !see_ge(pos, m, 401),
          "SEE promotion capture (e7xd8q vs Ke8 = 400)");

    // 7. King legality & quiet move: Rd3xd7 defended by Bb5 cannot be recaptured by Ke8 (+100);
    //    quiet move e2e4 has SEE = 0.
    pos.set_fen("4k3/3p4/8/1B6/8/3R4/8/4K3 w - - 0 1");
    m = pos.parse_uci_move("d3d7");
    check(!m.is_none() && see(pos, m) == 100 && see_ge(pos, m, 100) && !see_ge(pos, m, 101),
          "SEE king cannot capture defended piece (= 100)");

    pos.set_fen(Position::STARTPOS_FEN);
    m = pos.parse_uci_move("e2e4");
    check(!m.is_none() && see(pos, m) == 0 && see_ge(pos, m, 0) && !see_ge(pos, m, 1),
          "SEE quiet move (= 0)");
}

void test_repetition_and_fifty_move() {
    auto apply_uci_moves = [](Position& p, const std::vector<std::string>& moves) {
        for (const auto& uci : moves) {
            const Move m = p.parse_uci_move(uci);
            if (m.is_none() || !p.make_move(m)) {
                return false;
            }
        }
        return true;
    };

    // 1. Shuffling moves via UCI `position ... moves` path (Nf3 Nf6 Ng1 Ng8 repeated)
    Position pos;
    pos.set_fen(Position::STARTPOS_FEN);
    check(!pos.is_repetition(0), "Startpos initial occurrence is not repetition");

    check(apply_uci_moves(pos, {"g1f3", "g8f6", "f3g1", "f6g8"}),
          "Apply first Nf3 Nf6 Ng1 Ng8 cycle");
    check(!pos.is_repetition(0), "Second occurrence at root is not yet threefold");
    check(pos.is_repetition(4), "Second occurrence at search ply=4 (returning to root) is detected");

    check(apply_uci_moves(pos, {"g1f3", "g8f6", "f3g1"}),
          "Apply 3 more plies before third occurrence");
    check(!pos.is_repetition(0), "Position before f6g8 has only occurred twice");

    // Playing f6g8 completes threefold repetition of startpos
    check(apply_uci_moves(pos, {"f6g8"}), "Apply f6g8 completing threefold");
    check(pos.is_repetition(0), "Third occurrence of startpos is detected at ply=0");

    // 2. Irreversible move (pawn move or capture) resets halfmove_clock and prevents false repetition
    Position pos_irrev;
    pos_irrev.set_fen(Position::STARTPOS_FEN);
    apply_uci_moves(pos_irrev, {"g1f3", "g8f6", "f3g1", "f6g8"});
    check(pos_irrev.halfmove_clock() == 4 && pos_irrev.is_repetition(4),
          "Before pawn move: halfmove=4 and search-ply repetition active");
    apply_uci_moves(pos_irrev, {"a2a3"});
    check(pos_irrev.halfmove_clock() == 0 && !pos_irrev.is_repetition(4) && !pos_irrev.is_repetition(0),
          "Pawn move resets halfmove clock and clears prior repetition");

    // Capture also resets halfmove clock
    Position pos_cap;
    pos_cap.set_fen(Position::STARTPOS_FEN);
    apply_uci_moves(pos_cap, {"e2e4", "d7d5", "g1f3", "b8c6", "e4d5"});
    check(pos_cap.halfmove_clock() == 0 && !pos_cap.is_repetition(0),
          "Capture resets halfmove clock to 0");
    apply_uci_moves(pos_cap, {"c6b8", "f3g1", "b8c6", "g1f3"});
    check(!pos_cap.is_repetition(0),
          "Shuffling once after capture does not falsely report threefold repetition");

    // 3. Fifty-move rule: draw at halfmove_clock >= 100, unless position is checkmate
    Position pos_50;
    pos_50.set_fen("4k3/8/8/8/8/8/8/4K2R w - - 99 50");
    check(!pos_50.is_draw(1), "Halfmove=99 is not a 50-move draw");
    apply_uci_moves(pos_50, {"h1g1"});
    check(pos_50.halfmove_clock() == 100 && pos_50.is_draw(1),
          "Halfmove=100 is a 50-move draw");

    Position pos_50_mate;
    pos_50_mate.set_fen("6k1/6Q1/6K1/8/8/8/8/8 b - - 100 60");
    check(!pos_50_mate.is_draw(1), "Checkmate at halfmove=100 is NOT a 50-move draw");

    // Verify search finds mate in 1 reaching halfmove=100 instead of scoring 0
    Position pos_mate_in_1;
    pos_mate_in_1.set_fen("6k1/3Q4/6K1/8/8/8/8/8 w - - 99 60");
    Searcher searcher;
    SearchLimits limits;
    limits.max_depth = 3;
    const SearchResult mate_res = searcher.search(pos_mate_in_1, limits, true);
    check(mate_res.best_move.to_uci() == "d7g7" && mate_res.score >= SCORE_MATE_IN_MAX,
          "Search scores mate at halfmove=100 as mate instead of 50-move draw");

    // Verify root search always returns a legal bestmove even when already in threefold repetition
    Position pos_root_3fold;
    pos_root_3fold.set_fen(Position::STARTPOS_FEN);
    apply_uci_moves(pos_root_3fold, {"g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1", "f6g8"});
    limits.max_depth = 4;
    const SearchResult root_res = searcher.search(pos_root_3fold, limits, true);
    check(!root_res.best_move.is_none(), "Search at threefold-repeated root still returns a legal move");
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
    test_see();
    test_repetition_and_fifty_move();
    test_perft_suite();

    if (g_failures > 0) {
        std::cerr << "\n" << g_failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "\nAll tests passed!\n";
    return EXIT_SUCCESS;
}
