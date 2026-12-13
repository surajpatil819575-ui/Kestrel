## Evolutionary Search & SPRT Testing Log

Every search and evaluation change in **Kestrel** is developed on an isolated branch and tested in self-play using `fastchess` SPRT (`[0.00, 5.00]` bounds, `α = β = 0.05`). **Only `H1`-accepted (Elo-gaining) branches are merged into `main`**; failed or regressed ideas (`H0` accepted) are preserved unmerged on their branches as a transparent R&D trail.

<p align="left">
  <a href="https://github.com/surajpatil819575-ui/Kestrel/network">
    <img src="https://img.shields.io/badge/View_Live-Git_Network_Graph-6366F1?style=for-the-badge&logo=github" alt="Git Network Graph" />
  </a>
  <a href="https://github.com/surajpatil819575-ui/Kestrel/branches">
    <img src="https://img.shields.io/badge/Explore-All_10_Branches-10B981?style=for-the-badge&logo=git&logoColor=white" alt="All Branches" />
  </a>
  <a href="https://github.com/surajpatil819575-ui/Kestrel/tags">
    <img src="https://img.shields.io/badge/Releases-v0.2_to_v0.7-22D3EE?style=for-the-badge&logo=semver&logoColor=white" alt="Release Tags" />
  </a>
</p>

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

---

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

---

### Deep-Dive Experiment Cards (Click to Expand)

<details open>
<summary><b>🔬 Case Study 1: Isolating <code>feat/lazy-see-clean</code> from a Regressed Parent Branch</b> &nbsp; <code>+12.76 Elo</code></summary>

<br/>

- **Problem:** `feat/lazy-see` (`fb0dd7f`) was initially branched off `fix/repetition-detection`, which itself failed SPRT (`-7.93 Elo` / `-9.03 Elo`, `H0` accepted).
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
