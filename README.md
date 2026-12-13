## Evolutionary Search & SPRT Testing Log

<p align="left">
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/Protocol-UCI-10B981?style=for-the-badge" alt="UCI Protocol" />
  <img src="https://img.shields.io/badge/SPRT-fastchess-6366F1?style=for-the-badge" alt="fastchess SPRT" />
  <a href="https://github.com/surajpatil819575-ui/Kestrel/network">
    <img src="https://img.shields.io/badge/View_Live-Git_Network_Graph-22D3EE?style=for-the-badge&logo=github" alt="Git Network Graph" />
  </a>
  <a href="https://github.com/surajpatil819575-ui/Kestrel/branches">
    <img src="https://img.shields.io/badge/Branches-10-0891B2?style=for-the-badge&logo=git&logoColor=white" alt="All Branches" />
  </a>
  <a href="https://github.com/surajpatil819575-ui/Kestrel/tags">
    <img src="https://img.shields.io/badge/Latest_Tag-v0.7--aspiration-10B981?style=for-the-badge" alt="Latest Tag" />
  </a>
</p>

A clean, modular **C++20 UCI chess engine** built with an iterative, SPRT-verified engineering workflow:

- **Board Representation & Move Generation:** Magic Bitboards with `C++20 <bit>` intrinsics (`std::popcount`, `std::countr_zero`), full FEN parser, incremental 64-bit Zobrist hashing, and a zero-allocation hot path (`MoveList` on stack, `StateInfo` undo stack, 16-bit packed `Move`).
- **Perft & Correctness Suite:** Verified `perft` & `divide` across all 6 canonical Chess Programming Wiki positions plus unit tests (`tests/test_main.cpp`).
- **Evaluation:** Tapered Hand-Crafted Evaluation (HCE) with centralized `EvalParams` ready for Texel tuning.
- **Search Engine:** Alpha-Beta Negamax with Transposition Table, Quiescence Search, Static Exchange Evaluation (SEE + Lazy SEE), MVV-LVA, Killer & Gravity History Heuristics, Null Move Pruning, Reverse Futility Pruning & Futility Pruning, Logarithmic LMR, `improving` Flag, and Gradual Root Aspiration Windows.
- **UCI Protocol:** Clean separation between board/search and UCI (`uci`, `isready`, `ucinewgame`, `setoption`, `position`, `go`, `stop`, `quit`).
- **Release vs. Stats Builds:** Stripped `Release` binary (`-O3`/`/LTCG`) for maximum NPS & Elo, plus a `KESTREL_STATS=ON` build for search diagnostics (TT hit rates, NMP/LMR rates, first-move cutoff %).
- **Automated Testing:** `scripts/sprt.ps1` for `fastchess` SPRT (`vvstc`, `vstc`, `stc`, `ltc`) and GitHub Actions CI.

---

## Project Architecture

```text
Kestrel/
├── src/
│   ├── bitboard.cpp / .hpp    # Bitboards, magic sliding attack tables
│   ├── zobrist.cpp / .hpp     # 64-bit Zobrist hashing keys
│   ├── position.cpp / .hpp    # Board state, FEN, make/unmake, repetition & 50-move rules
│   ├── movegen.cpp / .hpp     # Legal/pseudo-legal move generation & stack MoveList
│   ├── perft.cpp / .hpp       # Perft & divide verification
│   ├── eval.cpp / .hpp        # Tapered HCE & EvalParams
│   ├── tt.cpp / .hpp          # Transposition table
│   ├── search.cpp / .hpp      # Negamax, qsearch, SEE, LMR, pruning, aspiration windows
│   ├── uci.cpp / .hpp         # UCI loop & option handling
│   └── main.cpp               # Entry point
├── tests/test_main.cpp        # Unit & perft test suite
├── scripts/sprt.ps1           # fastchess SPRT runner
├── build.ps1                  # Multi-mode CMake + Ninja build script
└── CMakeLists.txt
```

---

## Building & Testing

### Interactive Branch & Merge Graph

```mermaid
gitGraph
   commit id: "1c042d1 Initial C++20 baseline"
   branch feat/see-ordering
   checkout feat/see-ordering
   commit id: "6373c5d SEE capture ordering & qsearch"
   checkout main
   merge feat/see-ordering id: "+44.78 Elo (H1)" tag: "v0.2-see"

# Build both Release & Stats (with tests)
.\build.ps1 -Mode all -Test
```

Or build directly with CMake:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

---

## Quick UCI & Dev Commands

Run `.\build\release\kestrel.exe` and enter UCI or developer commands:

| Release / Branch | Feature Tested | Games | Score | Elo (`±95%`) | LLR | Status |
|---|---|---:|---:|---:|---:|---|
| [`v0.2-see`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/see-ordering) | SEE capture ordering & qsearch pruning | 1,412 | 56.41% | **+44.78 ± 15.19** | +2.95 | ✅ Merged (`H1`) |
| [`fix/repetition-detection`](https://github.com/surajpatil819575-ui/Kestrel/tree/fix/repetition-detection) | Root repetition boundary tweaks | 5,080 | 48.70% | -9.03 ± 7.48 | -2.95 | ❌ Discarded (`H0`) |
| [`v0.3-lazy-see`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/lazy-see-clean) | Lazy SEE in negamax & quiescence | 5,232 | 51.83% | **+12.76 ± 7.44** | +2.96 | ✅ Merged (`H1`) |
| [`v0.4-futility`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/futility-pruning) | Reverse Futility & Futility Pruning | 606 | 65.51% | **+111.46 ± 23.81** | +2.96 | ✅ Merged (`H1`) |
| [`v0.5-lmr-history`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/lmr-history) | Log LMR table & gravity history | 4,288 | 52.22% | **+15.40 ± 8.33** | +2.97 | ✅ Merged (`H1`) |
| [`feat/improving-flag`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-flag) | Improving flag in RFP, FP & LMR (v1) | 3,806 | 48.11% | -13.15 ± 8.91 | -2.96 | ❌ Discarded (`H0`) |
| [`feat/improving-rfp`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-rfp) | Improving flag restricted to RFP only | 2,630 | 47.07% | -20.37 ± 10.88 | -2.98 | ❌ Discarded (`H0`) |
| [`v0.6-improving`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-v2) | Improving flag v2 (fixed RFP bonus) | 6,228 | 51.57% | **+10.88 ± 6.73** | +2.95 | ✅ Merged (`H1`) |
| [`v0.7-aspiration`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/aspiration-windows) | Gradual root aspiration window loop | 3,278 | 52.82% | **+19.63 ± 9.59** | +2.95 | ✅ Merged (`H1`) |

---

## SPRT Testing with `fastchess`

1. Save your `main` baseline binary to `baselines\kestrel-main.exe`.
2. Build your feature branch with `.\build.ps1 -Mode release`.
3. Run an SPRT match (`elo0=0`, `elo1=5`, `alpha=0.05`, `beta=0.05`):

```powershell
.\scripts\sprt.ps1 -TimeControl vstc -Concurrency 4
```

Supported time controls in `scripts/sprt.ps1`:
- `vvstc` (`0.2+0.02`) · `vstc` (`0.5+0.05`) · `stc` (`10+0`) · `ltc` (`60+0.6`)

---

## Evolutionary Search & SPRT Testing Log

Every search and evaluation hypothesis is developed on an isolated branch and tested in self-play via `fastchess`. **Only `H1`-accepted (Elo-gaining) branches are merged into `main`**; regressed or inconclusive experiments (`H0` accepted) are preserved unmerged on their branches as a transparent R&D record.

### Interactive Branch & Merge Graph

```mermaid
gitGraph
   commit id: "1c042d1 Initial C++20 baseline"
   branch feat/see-ordering
   checkout feat/see-ordering
   commit id: "6373c5d SEE capture ordering & qsearch"
   checkout main
   merge feat/see-ordering id: "+44.78 Elo (H1)" tag: "v0.2-see"

   branch fix/repetition-detection
   checkout fix/repetition-detection
   commit id: "eed4141 Root rep boundary (-7.93 Elo, H0)"
   commit id: "d1f9cf7 Strict boundary (-9.03 Elo, H0)"
   branch feat/lazy-see
   checkout feat/lazy-see
   commit id: "fb0dd7f Lazy SEE (coupled to rep branch)"

   checkout main
   branch feat/lazy-see-clean
   checkout feat/lazy-see-clean
   commit id: "2c5c36a Isolated clean Lazy SEE"
   checkout main
   merge feat/lazy-see-clean id: "+12.76 Elo (H1)" tag: "v0.3-lazy-see"

   branch feat/futility-pruning
   checkout feat/futility-pruning
   commit id: "5fdafec RFP & Futility Pruning"
   checkout main
   merge feat/futility-pruning id: "+111.46 Elo (H1)" tag: "v0.4-futility"

   branch feat/lmr-history
   checkout feat/lmr-history
   commit id: "767d208 Log LMR & gravity history"
   checkout main
   merge feat/lmr-history id: "+15.40 Elo (H1)" tag: "v0.5-lmr-history"

   branch feat/improving-flag
   checkout feat/improving-flag
   commit id: "d7e9c63 Improving v1 (-13.15 Elo, H0)"

   checkout main
   branch feat/improving-rfp
   checkout feat/improving-rfp
   commit id: "63476cf Improving RFP-only (-20.37 Elo, H0)"

   checkout main
   branch feat/improving-v2
   checkout feat/improving-v2
   commit id: "b7cf1e0 Fixed RFP bonus"
   checkout main
   merge feat/improving-v2 id: "+10.88 Elo (H1)" tag: "v0.6-improving"

   branch feat/aspiration-windows
   checkout feat/aspiration-windows
   commit id: "4f03a18 Gradual aspiration loop"
   checkout main
   merge feat/aspiration-windows id: "+19.63 Elo (H1)" tag: "v0.7-aspiration"
```

### SPRT Match Summary (`fastchess`)

| Release / Branch | Feature Tested | Games | Score | Elo (`±95%`) | LLR | Status |
|---|---|---:|---:|---:|---:|---|
| [`v0.2-see`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/see-ordering) | SEE capture ordering & qsearch pruning | 1,412 | 56.41% | **+44.78 ± 15.19** | +2.95 | ✅ Merged (`H1`) |
| [`fix/repetition-detection`](https://github.com/surajpatil819575-ui/Kestrel/tree/fix/repetition-detection) | Root repetition boundary tweaks | 5,080 | 48.70% | -9.03 ± 7.48 | -2.95 | ❌ Discarded (`H0`) |
| [`v0.3-lazy-see`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/lazy-see-clean) | Lazy SEE in negamax & quiescence | 5,232 | 51.83% | **+12.76 ± 7.44** | +2.96 | ✅ Merged (`H1`) |
| [`v0.4-futility`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/futility-pruning) | Reverse Futility & Futility Pruning | 606 | 65.51% | **+111.46 ± 23.81** | +2.96 | ✅ Merged (`H1`) |
| [`v0.5-lmr-history`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/lmr-history) | Log LMR table & gravity history | 4,288 | 52.22% | **+15.40 ± 8.33** | +2.97 | ✅ Merged (`H1`) |
| [`feat/improving-flag`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-flag) | Improving flag in RFP, FP & LMR (v1) | 3,806 | 48.11% | -13.15 ± 8.91 | -2.96 | ❌ Discarded (`H0`) |
| [`feat/improving-rfp`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-rfp) | Improving flag restricted to RFP only | 2,630 | 47.07% | -20.37 ± 10.88 | -2.98 | ❌ Discarded (`H0`) |
| [`v0.6-improving`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/improving-v2) | Improving flag v2 (fixed RFP bonus) | 6,228 | 51.57% | **+10.88 ± 6.73** | +2.95 | ✅ Merged (`H1`) |
| [`v0.7-aspiration`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/aspiration-windows) | Gradual root aspiration window loop | 3,278 | 52.82% | **+19.63 ± 9.59** | +2.95 | ✅ Merged (`H1`) |

### Deep-Dive Experiment Cards (Click to Expand)

<details open>
<summary><b>🔬 Case Study 1: Isolating <code>feat/lazy-see-clean</code> from a Regressed Parent Branch</b> &nbsp; <code>+12.76 Elo</code></summary>

<br/>

- **Problem:** `feat/lazy-see` (`fb0dd7f`) was initially branched off `fix/repetition-detection`, which failed SPRT (`-7.93 Elo` / `-9.03 Elo`, `H0` accepted).
- **Engineering Action:** Separated the repetition experiments from the SEE optimization on a clean branch [`feat/lazy-see-clean`](https://github.com/surajpatil819575-ui/Kestrel/tree/feat/lazy-see-clean) directly on top of `v0.2-see`.
- **Result:** Passed `fastchess` SPRT cleanly (`+12.76 ± 7.44 Elo`, `2100W - 1908L - 1224D` over 5,232 games) and tagged **`v0.3-lazy-see`**.
- **Compare:** [Diff `v0.2-see...v0.3-lazy-see`](https://github.com/surajpatil819575-ui/Kestrel/compare/v0.2-see...v0.3-lazy-see)

</details>

<details>
<summary><b>🔬 Case Study 2: Three Iterations to Make the <code>improving</code> Flag Pass SPRT</b> &nbsp; <code>-13.15 → -20.37 → +10.88 Elo</code></summary>

<br/>

1. **`feat/improving-flag` (Rejected — `-13.15 Elo`, 3,806 games):** Applied static eval `improving` across RFP, futility pruning, and LMR; rejected by `H0`.
2. **`feat/improving-rfp` (Rejected — `-20.37 Elo`, 2,630 games):** Narrowed `improving` to RFP only; still regressed and rejected by `H0`.
3. **`feat/improving-v2` (Accepted — `+10.88 Elo`, 6,228 games):** Fixed the RFP bonus logic (`b7cf1e0`), passed SPRT (`LLR: +2.95`), and merged as **`v0.6-improving`**.
- **Compare:** [Diff `v0.5-lmr-history...v0.6-improving`](https://github.com/surajpatil819575-ui/Kestrel/compare/v0.5-lmr-history...v0.6-improving) · [Rejected v1 vs Accepted v2](https://github.com/surajpatil819575-ui/Kestrel/compare/feat/improving-flag...feat/improving-v2)

</details>

<details>
<summary><b>🔬 Case Study 3: Re-testing <code>feat/lmr-history</code> at Longer Time Control (<code>vvstc</code> → <code>vstc</code>)</b> &nbsp; <code>+15.40 Elo</code></summary>

<br/>

- **Observation:** At ultra-fast `vvstc` (`sprt_lmr.log`), logarithmic LMR + gravity history scored `+2.54 ± 5.50 Elo` after 10,000 games (`LLR: +0.26`, inconclusive).
- **Validation:** Re-ran at `vstc` (`sprt_lmr_vstc.log`), where deeper search trees showed a clear **`+15.40 ± 8.33 Elo`** gain (`LLR: +2.97` in 4,288 games) and merged as **`v0.5-lmr-history`**.
- **Compare:** [Diff `v0.4-futility...v0.5-lmr-history`](https://github.com/surajpatil819575-ui/Kestrel/compare/v0.4-futility...v0.5-lmr-history)

</details>
