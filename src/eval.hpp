#pragma once

#include "position.hpp"
#include "types.hpp"

#include <array>

namespace kestrel::eval {

struct TaperedScore {
    Score mg = 0;
    Score eg = 0;

    constexpr TaperedScore operator+(const TaperedScore& o) const {
        return {mg + o.mg, eg + o.eg};
    }
    constexpr TaperedScore operator-(const TaperedScore& o) const {
        return {mg - o.mg, eg - o.eg};
    }
    constexpr TaperedScore& operator+=(const TaperedScore& o) {
        mg += o.mg;
        eg += o.eg;
        return *this;
    }
    constexpr TaperedScore& operator-=(const TaperedScore& o) {
        mg -= o.mg;
        eg -= o.eg;
        return *this;
    }
};

// Centralized tunable parameters — designed to be serialized/tuned later via Texel tuning.
struct EvalParams {
    std::array<TaperedScore, PIECE_TYPE_NB> piece_value{};
    std::array<std::array<TaperedScore, SQUARE_NB>, PIECE_TYPE_NB> pst{};
    TaperedScore bishop_pair{30, 45};
    TaperedScore doubled_pawn{-12, -18};
    TaperedScore isolated_pawn{-14, -18};
    std::array<TaperedScore, 8> passed_pawn_bonus{};
    TaperedScore rook_open_file{22, 12};
    TaperedScore rook_semi_open_file{12, 8};
    TaperedScore tempo_bonus{10, 8};
};

const EvalParams& default_params();
Score evaluate(const Position& pos);
Score evaluate(const Position& pos, const EvalParams& params);

} // namespace kestrel::eval
