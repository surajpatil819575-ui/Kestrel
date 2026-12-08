#include "uci.hpp"

#include "eval.hpp"
#include "perft.hpp"

#include <iostream>
#include <sstream>

namespace kestrel {

namespace {

inline constexpr const char* ENGINE_NAME = "Kestrel 0.1.0";
inline constexpr const char* ENGINE_AUTHOR = "Sarvadnya";

} // namespace

UciEngine::~UciEngine() {
    stop_search();
}

void UciEngine::stop_search() {
    searcher_.stop();
    if (search_thread_.joinable()) {
        search_thread_.join();
    }
}

void UciEngine::cmd_position(std::istringstream& ss) {
    std::string token;
    if (!(ss >> token)) return;

    if (token == "startpos") {
        pos_.set_fen(Position::STARTPOS_FEN);
        if (ss >> token && token != "moves") {
            return;
        }
    } else if (token == "fen") {
        std::string fen;
        while (ss >> token && token != "moves") {
            if (!fen.empty()) fen += ' ';
            fen += token;
        }
        if (!pos_.set_fen(fen)) {
            std::cout << "info string Invalid FEN\n";
            return;
        }
    } else {
        return;
    }

    if (token == "moves") {
        while (ss >> token) {
            const Move m = pos_.parse_uci_move(token);
            if (m.is_none() || !pos_.make_move(m)) {
                std::cout << "info string Illegal move in position command: " << token << "\n";
                break;
            }
        }
    }
}

void UciEngine::cmd_setoption(std::istringstream& ss) {
    std::string token, name, value;
    while (ss >> token) {
        if (token == "name") {
            while (ss >> token && token != "value") {
                if (!name.empty()) name += ' ';
                name += token;
            }
            if (token == "value") {
                while (ss >> token) {
                    if (!value.empty()) value += ' ';
                    value += token;
                }
            }
            break;
        }
    }

    if (name == "Hash" && !value.empty()) {
        try {
            const size_t mb = static_cast<size_t>(std::stoul(value));
            searcher_.set_hash_mb(mb);
        } catch (...) {
        }
    }
}

void UciEngine::cmd_go(std::istringstream& ss) {
    stop_search();

    SearchLimits limits;
    std::string token;
    int perft_depth = -1;

    while (ss >> token) {
        if (token == "infinite") {
            limits.infinite = true;
        } else if (token == "depth" && (ss >> limits.max_depth)) {
        } else if (token == "nodes" && (ss >> limits.max_nodes)) {
        } else if (token == "movetime" && (ss >> limits.movetime_ms)) {
        } else if (token == "wtime" && (ss >> limits.time_ms[WHITE])) {
        } else if (token == "btime" && (ss >> limits.time_ms[BLACK])) {
        } else if (token == "winc" && (ss >> limits.inc_ms[WHITE])) {
        } else if (token == "binc" && (ss >> limits.inc_ms[BLACK])) {
        } else if (token == "movestogo" && (ss >> limits.movestogo)) {
        } else if (token == "perft" && (ss >> perft_depth)) {
        }
    }

    if (perft_depth >= 0) {
        const PerftResult res = perft_timed(pos_, perft_depth, true);
        std::cout << "\nNodes searched: " << res.nodes
                  << " (" << res.elapsed_ms << " ms, " << res.nps << " nps)\n";
        return;
    }

    Position pos_copy = pos_;
    search_thread_ = std::thread([this, pos_copy, limits]() mutable {
        const SearchResult res = searcher_.search(pos_copy, limits, false);
        std::cout << "bestmove " << res.best_move.to_uci() << std::endl;
    });
}

void UciEngine::handle_command(const std::string& line) {
    std::istringstream ss(line);
    std::string cmd;
    if (!(ss >> cmd)) return;

    if (cmd == "uci") {
        std::cout << "id name " << ENGINE_NAME << "\n"
                  << "id author " << ENGINE_AUTHOR << "\n"
                  << "option name Hash type spin default 16 min 1 max 2048\n"
                  << "uciok" << std::endl;
    } else if (cmd == "isready") {
        std::cout << "readyok" << std::endl;
    } else if (cmd == "ucinewgame") {
        stop_search();
        searcher_.clear_tt();
        pos_.set_fen(Position::STARTPOS_FEN);
    } else if (cmd == "setoption") {
        stop_search();
        cmd_setoption(ss);
    } else if (cmd == "position") {
        stop_search();
        cmd_position(ss);
    } else if (cmd == "go") {
        cmd_go(ss);
    } else if (cmd == "stop") {
        stop_search();
    } else if (cmd == "d") {
        std::cout << pos_.pretty() << std::flush;
    } else if (cmd == "eval") {
        std::cout << "Static eval: " << eval::evaluate(pos_) << " cp\n";
    } else if (cmd == "perft") {
        int depth = 1;
        ss >> depth;
        const PerftResult res = perft_timed(pos_, depth, false);
        std::cout << "perft(" << depth << ") = " << res.nodes
                  << " [" << res.elapsed_ms << " ms, " << res.nps << " nps]\n";
    } else if (cmd == "divide") {
        int depth = 1;
        ss >> depth;
        const PerftResult res = perft_timed(pos_, depth, true);
        std::cout << "divide(" << depth << ") = " << res.nodes
                  << " [" << res.elapsed_ms << " ms, " << res.nps << " nps]\n";
    } else if (cmd == "bench") {
        stop_search();
        int depth = 8;
        ss >> depth;
        searcher_.run_bench(depth);
    }
}

void UciEngine::loop() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == "quit") {
            stop_search();
            break;
        }
        handle_command(line);
    }
}

} // namespace kestrel
