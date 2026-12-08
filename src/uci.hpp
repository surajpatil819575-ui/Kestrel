#pragma once

#include "position.hpp"
#include "search.hpp"

#include <string>
#include <thread>

namespace kestrel {

class UciEngine {
public:
    UciEngine() = default;
    ~UciEngine();

    void loop();
    void handle_command(const std::string& line);

private:
    void cmd_position(std::istringstream& ss);
    void cmd_go(std::istringstream& ss);
    void cmd_setoption(std::istringstream& ss);
    void stop_search();

    Position pos_;
    Searcher searcher_;
    std::thread search_thread_;
};

} // namespace kestrel
