# Kestrel — C++20 Bitboard Chess Engine

A clean, modular C++20 chess engine built around the core engineering workflow:
- **Magic Bitboards** & `C++20 <bit>` intrinsics (`std::popcount`, `std::countr_zero`)
- **Zero-allocation hot path** (`MoveList` on stack, `StateInfo` undo stack, 16-bit packed `Move`)
- **Full FEN parser** & incremental **Zobrist hashing**
- **Verified `perft` & `divide`** across all 6 canonical Chess Programming Wiki positions
- **UCI protocol** cleanly separated from board/search (`uci`, `isready`, `ucinewgame`, `setoption`, `position`, `go`, `stop`, `quit`)
- **Tapered HCE** with centralized `EvalParams` ready for Texel tuning
- **Alpha-Beta Negamax** with Transposition Table, Quiescence Search, MVV-LVA, Killers, History, Null Move Pruning, Aspiration Windows, and Late Move Reductions
- **Release vs Stats builds**: stripped `Release` binary for maximum NPS & Elo, plus `KESTREL_STATS=ON` build for search diagnostics (TT hits, NMP/LMR rates, first-move cutoff %)
- **SPRT & CI ready**: `scripts/sprt.ps1` for `fastchess` (`vvstc`, `vstc`, `stc`, `ltc`) and GitHub Actions CI

## Building

```powershell
# Build optimized Release binary + run unit & perft tests
.\build.ps1 -Mode release -Test

# Build Stats/Diagnostic binary (prints TT/NMP/LMR stats via `info string`)
.\build.ps1 -Mode stats

# Build both
.\build.ps1 -Mode all -Test
```

## Quick CLI Commands

Run `.\build\release\kestrel.exe` and type UCI or dev commands:

```text
uci
isready
position startpos
perft 5
divide 2
bench 8
position fen 1r3rk1/pp3ppp/2p1b3/3nNn2/2BPN3/8/PP3PPP/3RR1K1 w - - 6 19
go movetime 1000
quit
```

## SPRT Testing with `fastchess`

1. Save your `main` baseline binary to `baselines\kestrel-main.exe`.
2. Build your feature branch with `.\build.ps1 -Mode release`.
3. Run an SPRT match:

```powershell
.\scripts\sprt.ps1 -TimeControl vstc -Concurrency 4
```
