#include "search.hpp"
#include "uci.hpp"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    if (argc >= 2 && std::string(argv[1]) == "bench") {
        const int depth = (argc >= 3) ? std::stoi(argv[2]) : 8;
        kestrel::Searcher searcher;
        searcher.run_bench(depth);
        return 0;
    }

    kestrel::UciEngine engine;
    engine.loop();
    return 0;
}
