# 0.2.0-rc.1 · local verification

2027-01-01, macOS 27.2.1 arm64, Apple Clang 21.0.0, CMake 4.5.0, Swift 6.4.2, Python 3.15.2. The comparison version was the original 0.1.0 prototype. The local mechanical gates passed. Licensing and publication were approved after the mechanical verification. Human feedback is planned after distribution. All five settings remain provisional, and **19×19 remains experimental**.

## Correctness and integration

- The release build and the combined ASan/UBSan RelWithDebInfo build each passed all seven CTest targets. The five original targets were retained and expanded. New targets inspect private root choices independently from final moves and exercise the policy on all board sizes.
- The independent board oracle checks legality over all points and passes during seeded legal sequences for all 12 size, ko and suicide combinations. Additional checks cover replay, two passes, undo, setup, invalid input, state after rejection, 24 handicap placements and triple ko. The positional index preserved all 30 baseline game sequences before the policy changes. Every hash match still requires exact board equality.
- C calls with invalid colors previously returned GP_TURN. Now they return GP_INVALID. The other valid color still gets GP_TURN. A C translation unit linked to the static library, and a SwiftPM XCTest imported Practice, queried without mutation, committed and undid a move. The interactive GTP test passed on CMake and SwiftPM executables. It covers IDs, framing, error recovery, nonalternating play, same-color passes, scoring and history limits.
- The previous 4,096-ply limit could prevent the last pass. With the pass reserve, a C triple-ko cycle can finish at 4,097 or 4,098 plies. A separate GTP sequence reaches the limit with no passes, rejects further placement, generates two passes, scores and resets. An internal simulation replay error now propagates as GP_INTERNAL. That exceptional path was reviewed, not fault-injected.
- Apple arm64 iOS and iOS Simulator cross-builds compiled and linked the core and C caller with SDK 27.2 and minimum OS 15.0. The linked platform tags were checked. Neither executable was installed or run on iOS. Linux, Windows, actual mobile latency, heat, power and cross-platform determinism remain unverified.

## Pass and tactical decisions

The original 27 positions still passed at all five levels. The new cases add checks for both colors on 9, 13 and 19, including non-atari connection and cut retention, opposite atari roles, settled strips of territory, and a last shared point under both large positive and negative komi. These are regression checks with small constructed examples. They establish neither rank nor life-and-death accuracy.

| Check | 0.1.0 | Candidate |
| --- | --- | --- |
| 9×9 with 44 stones and 36 legal placements, White to move | All five levels passed without searching | All five searched 64 simulations and played G4 |
| Prior 9×9 practice game, Black to play after 62 moves | Passed and allowed J9 against F9–H9 | Connected at E9 after replay through GTP |
| Corner capture at 0 ms | 0/25 | 25/25, also 25/25 at each of 1, 5 and 100 ms |
| Small 9×9 corner invasion | 0/100 choices | A probe survived root selection, chosen 0/100 |
| Quiet connection E4 on 19×19 | 0/100 | Retained and chosen 5/100 |
| Empty 19×19, any 3–3 | 0/100 | 30/100 |

The 100-query checks use 20 seeds × five levels and 64 simulations. A retained probe can lose to more useful moves. No particular small invasion or quiet connection is required to win. The throw-in test sets Black C1, C2, A3, B3 and White B1, B2. Black A1 has one liberty. If White takes at A2, Black can legally retake at A1 for three stones. All sizes retained this candidate. The test checks the sequence by actually playing it.

## Openings and level comparison

The 256-simulation GTP opening pilot used seeds 42, 77 and 480 at levels 1, 3 and 5 for each size, 18 plies per sequence. Counts below use distance to the nearest edge. Moves on lines one and two may be justified by contact.

| Size | First four low moves, old → RC, out of 36 | Plies 5–16 low moves, old → RC, out of 108 | Distinct RC first moves in separate 100-query test |
| --- | ---: | ---: | ---: |
| 9 | 8 → 0 | 30 → 29 | 19 |
| 13 | 0 → 0 | 9 → 4 | 14 |
| 19 | 0 → 0 | 5 → 2 | 12 |

On 19×19 at level 5, seed 42, the old opening was `D16 Q4 Q16 D4 K4 K16 Q10 D10`. The new one was `Q16 D16 R4 D4 F17 P3 M17 Q6`. The four corners still tend to come first. Level 1, seed 42 still produced B2 on move 15. Greater variety is measurable. Whether it feels natural remains open.

A separate matched test used empty boards and responses to one stone on each size, five seeds and all levels, 450 queries per version. All generated moves were legal. Out of 30 position/seed combinations, level choices differed on 0 → 0 with zero time, 21 → 15 at 64 simulations and 27 → 20 at 256. Narrowing the selection window reduced some variation. The new first two presets allow more simulations while keeping their time limits.

The levels bench uses seed 42 at three stages on each board. Each cell summarizes nine searches per level per mode. Fixed runs completed 256 simulations and used 256 nodes each. Timed node totals may include an interrupted expansion. The sample moves are for an empty 19×19.

| Level | Fixed median ms | Default median ms | Default completed / nodes, medians | Example fixed → default |
| --- | ---: | ---: | ---: | --- |
| 1 | 18.16 | 37.41 | 512 / 512 | C17 → Q3 |
| 2 | 18.45 | 188.67 | 2,400 / 2,400 | C17 → C3 |
| 3 | 18.48 | 800.00 | 10,886 / 10,887 | C17 → D3 |
| 4 | 18.42 | 1,200.00 | 15,905 / 15,906 | Q16 → D4 |
| 5 | 18.48 | 1,800.00 | 23,786 / 23,787 | Q16 → D4 |

## Completion and tradeoffs

The games bench uses positional superko, suicide forbidden, komi 7.5 and the pairs 1–2, 2–3, 3–4, 4–5, 5–1, swapping colors on each size. Seeds 134–138 form the first set and 234–238 a second set after policy selection. Even seeds start with two opposite corners. Levels use 7, 10, 13, 16 or 19 simulations with a 5 s guard. Every queried move is checked for legality before commit. The bench now fails on incomplete games and broad pass or cleanup outliers. All 60 candidate sequences matched on replay.

| 30-game set | Finished | Extra passes | Stones lost within four plies | Moves since a large lead |
| --- | ---: | ---: | ---: | ---: |
| Original | 30 | 8 | 54 | 65 |
| Candidate | 30 | 5 | 44 | 114 |
| Original, second seeds | 30 | 5 | 50 | 157 |
| Candidate, second seeds | 30 | 4 | 58 | 125 |

- In the first set, median plies by board changed from 69.5 / 131 / 279.5 to 65.5 / 133 / 285.5. All finished within twice the board area. The candidate's earliest passes were plies 53, 120 and 252 respectively.
- The lead counter includes non-passes starting at the first absolute raw margin over 20% of board area after half the board area in plies. It rose overall from 222 to 239. These counts include live fights. In the 13×13 seed 137 game with level 5 Black and 4 White, the counter flagged 51 moves. Inspection at ply 86 showed a largely open lower edge. The last moves were `A9 D1 A13 C13 A12 B13 B1 C1 pass pass`. None of that game's new stones disappeared within four plies. Cleanup quality remains uncertain.
- Placements leaving the new chain in atari increased from 15 to 46 across both sets. Of the 46, 24 took enemy stones and 22 were throw-ins. Immediate capture followed 19 of those throw-ins. All 19 were followed by recapture at the original point for at least two stones. This measures local exchanges and cannot prove the whole-board decision.
- Some passes still precede useful moves. On 19×19 seed 135, Black level 3, White level 2, the last six moves were `pass S2 pass T1 pass pass`. Neither the static pass test nor the short rollouts settle every corner.

### Policy selection

Incremental builds used the same first 30 games. The history change alone matched the original sequences. The region, defensive and tactical changes finished all games with eight extra passes. Giving every cut and connection a strong bonus alongside the new opening increased the lead counter to 266. A uniformly weak bonus failed the cut-retention test. Conditioning cuts on nearby support and reserving a separate slot for a cut improved candidate coverage. In that version, varying rollout length from 24 to 72 by level produced 14 extra passes and 55 losses within four plies. With the same budgets and selection windows, a shared 48-move horizon gave five and 44. Only the shared horizon remains. These small comparisons guided selection and do not establish a statistical advantage.

### Real preset games

The GTP preset script used seed 480 and unmodified per-level budgets. Each pair swapped colors and started empty. The six candidate games finished and scored after two consecutive passes. The following is one complete 9×9 candidate record, Black level 3 against White level 1. Raw area was B+9.5.

```text
F7 G3 C6 C3 E4 G5 D3 D4 C4 D5 C5 E3 D2 F3 F5 E5 F4 F6
C2 G4 B3 H6 D6 H2 E6 G6 H8 F5 G7 H7 B8 E8 E7 G8 F8 G9
D8 E9 F9 E2 H9 E1 D9 D1 C1 G1 J7 H1 J8 J5 J6 H5 pass pass
```

| Board | Black / White | Plies old → RC | Game seconds old → RC | RC raw area |
| --- | --- | ---: | ---: | --- |
| 9 | 3 / 1 | 65 → 54 | 25.93 → 21.34 | B+9.5 |
| 9 | 1 / 3 | 69 → 68 | 24.53 → 25.01 | W+14.5 |
| 13 | 1 / 2 | 140 → 132 | 6.56 → 14.0 | W+24.5 |
| 13 | 2 / 1 | 141 → 129 | 9.49 → 15.79 | W+48.5 |
| 19 | 1 / 2 | 267 → 268 | 12.37 → 34.86 | W+8.5 |
| 19 | 2 / 1 | 259 → 258 | 13.07 → 35.14 | W+20.5 |

The first two presets now allow twice the simulations. This cost time in the 13×13 and 19×19 pairs. The longest of those four games took 35.14 seconds for 258 plies, about 136 ms per move including protocol overhead.

One pair per size and correlated self-play are insufficient for a rating or a claim of monotonic difficulty. Timed games can vary with scheduling. The score assumes all stones remaining on the board count.

## Performance, memory and cancellation

Release level 3, five queries per stage, seeds 42–46. Stage positions use zero simulations and seed 77. Positions can differ by version. Each entry below reports opening, middle and late measurements in milliseconds. The nearest-rank p95 of five equals the maximum. Some local work overlapped these runs. Measurements are samples with cooperative deadlines.

| Board and plies | Original p50 | RC p50 | RC p95 / maximum |
| --- | --- | --- | --- |
| 9 · 0, 27, 48 | 737, 800, 800 | 640, 800, 745 | 648, 800, 800 |
| 13 · 0, 56, 101 | 587, 800, 800 | 442, 800, 800 | 444, 800, 800 |
| 19 · 0, 120, 216 | 433, 800, 800 | 349, 800, 800 | 357, 800, 800 |

The slowest normal call took 800.018 ms. In a separate comparison with **identical original positions** and 512 simulations, median times fell at all nine checkpoints. For example at 19×19 ply 216, the median changed from 63.73 to 55.77 ms. The maximum on empty 9×9 increased from 23.36 to 36.80 ms despite the lower median.

- At 0 / 300 / 1,000 plies of the same 19×19 history and 100 ms per search, the original audit measured median completed simulations of 3,929 / 729 / 652. A fresh baseline run gave 3,202 / 648 / 536. The indexed candidate gave 4,386 / 773 / 920. Board complexity and scheduling also affect throughput. A separate stress run recorded at most 0.138 ms at zero budget through ply 4,095, followed by an immediate cap pass at 4,096. It completed 100 full histories with resets.
- Normal node reservation was 512,000 bytes. Timing-process peak RSS rose from 1.656 to 2.906 MiB. The repeated games process rose from 1.641 to 3.172 MiB. In the two-handle maximum-budget audit probe, combined reservation was 64 MiB, node use 288,032 bytes and peak process RSS 3.641 MiB. After 20 more short searches the peak was unchanged. The longer reset and cancellation stress process peaked at 8.69 MiB. None of these runs faulted in every page of two full arenas. High-water marks cannot exclude leaks.
- For 20 cancellations per board after 8 ms, p95 including join was 0.024 / 0.017 / 0.029 ms. At ply 1,000 with maximum settings, startup, 8 ms and 400 ms cancellation probes all returned GP_CANCELLED with untouched output. The worst observed delay was 0.048 ms. This is not a hard scheduling bound.

## Release boundary

The source archive uses an explicit file list, includes the candidate docs and tests, and excludes logs, internal design and review files, credentials and generated builds. The runtime has no third-party engine, external model or online dependency. The source inventory and dependencies were inspected locally. This does not establish legal ownership. The MIT notice was finalized after verification. No publication, host-app integration or device installation was performed during the mechanical verification. Use the [feedback template](.github/ISSUE_TEMPLATE/practice.md) after distribution to capture problematic move sequences, pass timing and perceived difficulty.
