# Go Practice Engine

**A lightweight, offline Go (囲碁) engine built for comfortable practice matches.**

Go Practice is intended for beginners and intermediate players who want a responsive training opponent, and for developers who want to add computer opponents to their own Go applications. Its goal is enjoyable, natural practice rather than maximum competitive strength.

The engine uses a bounded Monte Carlo tree search with original local Go heuristics. It runs entirely on the CPU in C++17, with no neural-network weights, training data, external engine or network connection.

### Features

- **Practice first:** five adjustable presets, designed for different response times and levels of search. These are provisional settings, not certified ranks.
- **Flexible board sizes:** 9×9 and 13×13, with experimental support for 19×19.
- **Portable integration:** a C API (ABI version 1), GTP v2 command-line interface, CMake and Swift Package Manager.
- **Local and private:** no online calls, telemetry, accounts or background computation. Your host application controls game records and final scoring.
- **Small footprint:** standard-library-only runtime, configurable time/node limits, bounded node allocation and cancellation.
- **Open source:** [MIT License](LICENSE).

### 日本語

囲碁の練習対局に特化した軽量・オフライン動作のオープンソースエンジンです。最高棋力ではなく、初心者から中級者までが気軽に対局できることを重視しています。9路・13路と実験的な19路に対応し、5段階の難易度設定を備えます。

C++17で実装されており、学習済みモデルや外部サービスを必要としません。C API、GTP、CMake、Swift Package Managerを通じて、さまざまな囲碁アプリへの組み込みを想定しています。

### Project status

Version **0.2.0-rc.1** is a public release candidate. Start with 9×9 at level 1 or 2 for short turns. The engine does not resign. It is not a professional-strength analysis tool or a complete implementation of national scoring rules. Playing quality and perceived difficulty will be refined through real-user feedback. See [verification](VERIFICATION.md), [changes and migration notes](CHANGELOG.md), and [the feedback template](.github/ISSUE_TEMPLATE/practice.md).

## Build and play

Use CMake 3.20+ for the commands below and a C++17 toolchain. Tests also need a C compiler, threads and Python 3.8+. Pass `-DBUILD_TESTING=OFF` to omit the harnesses and Python dependency.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/practice-gtp
```

Enter one command per line. You play Black in this example. Each response starts with `=` for success or `?` for failure and ends with a blank line.

```text
boardsize 9
clear_board
komi 6.5
gp-level 2
gp-seed 42
play b D4
genmove w
showboard
undo
genmove w
quit
```

The CLI starts on 19×19 with komi 7.5, positional superko, suicide forbidden, level 3 and seed 42. Coordinates start at A1 in the lower left and skip I. `boardsize` clears the board. `clear_board` retains the size, komi, rules and search settings. `fixed_handicap 2` through `9` require a fresh board and leave komi to the controller.

| Command | Behavior |
| --- | --- |
| `list_commands`, `known_command NAME` | Discover supported commands. Only the required GTP v2 set and selected extras are implemented. |
| `play COLOR VERTEX`, `genmove COLOR` | Both commit. GTP accepts either color even after a move of that color. Any two consecutive passes, including two by the same color, stop play until undo or reset. |
| `gp-rules positional forbid` | On a fresh board select `positional` or `simple` and `allow` or `forbid` suicide. |
| `gp-level 1` through `5` | Reset the search limits for this level, retaining the seed. |
| `gp-budget 5000 128` | Set time in ms and maximum simulations. First bound reached wins. Either zero requests a legal fallback. |
| `gp-seed 42` | Set an unsigned 64-bit seed. |
| `final_score` | After two passes, raw area assuming every remaining stone counts. Returns an error before then. |
| `final_status_list` | Unsupported. Returns unknown command. No tournament time control or SGF loading. |

After two passes, further `play` returns `game finished`, while `genmove` returns `cannot generate move`. At the history limit, placing a stone returns `history limit`. Passes remain available. Use `undo` to step back or `clear_board` for a new game.

## C and Swift hosts

Use [practice.h](Sources/Practice/include/practice.h) and link `practice` with the C++ runtime. [tests/abi.c](tests/abi.c) is a compiled C example. A host can use this sequence for the first move on a fresh board.

```c
#include "practice.h"

int first_move(void) {
    gp_engine *e = gp_create(GP_ABI_VERSION, 9, GP_POSITIONAL_SUPERKO, GP_FORBID_SUICIDE);
    if (!e) return GP_INTERNAL;
    gp_options options;
    gp_result result;
    int rc = gp_defaults(2, &options);
    if (!rc) rc = gp_search(e, 1, &options, &result);
    if (!rc) rc = gp_legal(e, GP_BLACK, result.move);
    if (!rc) rc = gp_play(e, GP_BLACK, result.move);
    gp_destroy(e);
    return rc;
}
```

SwiftPM exposes the C module as the library product `Practice`. See [the Swift caller test](tests/Swift/Smoke.swift) for a Swift caller. The package also builds the CLI. Run the XCTest to verify import, query, commit and undo. On Swift 6.4 the optional `-debug-info-format none` avoids a separate debug symbol generation step.

```sh
swift build -c release
swift test -c release
```

- Use the matching ABI version and initialize options with `gp_defaults`. Return codes are in the header. Buffers and output structures remain caller-owned. Supply at least size² bytes for each board, owner or flag map. Index with `x + size*y`, zero-based. Pass is −1.
- Keep a handle per game. Serialize calls on it except for `gp_cancel`. Different instances can search independently. Keep all inputs and the handle alive through return and join any cancel callers before destruction. A dangling pointer or a false buffer length is unsafe.
- Search is synchronous and leaves the game untouched. Give each request a fresh nonzero ID. A matching atomic cancel returns 1 and guarantees `GP_CANCELLED` with no result write. An early, stale or late cancel returns 0. A caller racing startup can retry while the request is outstanding. There is no persistent cancellation flag.
- Time expiry returns `GP_OK` and a move from completed work or a legal fallback. Stop reasons are `GP_TIME`, `GP_NODES` (simulation count), `GP_ARENA`, `GP_SETTLED` (pass policy) and `GP_CAP_PASS` (history reserve). Internal tree replay failure returns `GP_INTERNAL` without a result. Check host turn and legality again before committing. At zero time, the engine checks atari liberties first, then falls back to a usable point or pass. The full positional ranking may be skipped. Zero simulations with ample time still evaluates the root.
- Options allow up to 60,000 ms, 10 million simulations and a 32 MiB node arena. At most one node is added per simulation. The default arena cap is 32 MiB and can be reduced. Only enough slots for the simulation limit are reserved. Used slots, including a possible interrupted expansion, differ from completed simulations. History, scratch space, the allocator and host memory are outside the arena.
- Cancellation and deadlines are cooperative. Checks run during candidate enumeration, descent and rollouts. Copying bounded history, finding a legal fallback, scoring, validation, allocation and scheduling can add latency. The host owns the clock.

## Rules and scoring

The C API enforces turn. Colors outside 1 and 2 return `GP_INVALID`. The other valid color returns `GP_TURN`, even at game end. The correct side receives `GP_FINISHED` after two passes. Legal moves capture adjacent enemy chains first, then remove any own chain without liberties if suicide is enabled. Simple ko compares with the board before the previous move. Positional superko compares with every earlier board including the initial setup, ignoring side to move. Hash matches require byte equality. Pass bypasses repetition. With positional superko even allowed suicide cannot repeat a board.

The normal limit is 4,096 plies. At the limit, placements return `GP_LIMIT` and search returns an immediate pass with `GP_CAP_PASS`. Up to two additional passes may be committed to finish. Allow up to 4,098 plies plus setup when sizing a host record. Snapshot storage may retain capacity after undo or setup until destruction. Undo restores the previous snapshot including turn, pass count and repetition history. Komi is independent of undo. Setup replaces the initial position, validates that all chains have liberties and clears prior history. Replay the full move sequence to preserve repetition rights. Handicap is setup and cannot be undone.

Area counts stones and empty regions touching only one color. Mixed or unbordered regions are neutral. Subtract komi from Black's margin. Ownership is tentative, especially before the end when even one stone can border the entire empty board. The optional dead-candidate map only marks chains with one liberty for low-confidence review. A marked chain may escape, and an unmarked one may be dead. No stones are removed by estimates.

Hosts must reconcile repetition, suicide, handicap, komi, pass, dead stones and scoring with their own rules. These options do not implement a named national ruleset, situational superko, seki adjudication, territory scoring or a full Tromp–Taylor ruleset. The host owns approval of the final score, persistent history and presentation.

## Practice policy

| Level | Time cap (ms) | Simulation cap | Selection window |
| --- | ---: | ---: | ---: |
| 1 | 100 | 512 | 0.048 |
| 2 | 300 | 2,400 | 0.036 |
| 3 | 800 | 16,000 | 0.024 |
| 4 | 1,200 | 24,000 | 0.012 |
| 5 | 1,800 | 32,000 | 0 |

With enough time the root scans every intersection. Captures, escapes and verified recapture opportunities receive priority. For ordinary play it keeps up to 16 comparable points and room for one cut and one exploratory invasion. Opening preferences use the third and fourth lines and distances to friendly and opposing stones. Local features distinguish separate chains, diagonal support, eye shape and unsupported cuts.

A static pass decision weighs neutral points, fragile connections and space to establish a group. Even late in a game, an opponent-bordered region of at least 24 points with a clear 3×3 interior can invite invasion. A small speculative probe alone cannot keep play going. A one-stone self-atari that threatens an opponent can enter search if taking it allows a legal recapture of more stones. The opponent can decline. These heuristics affect search only. A missed invasion or unnecessary late move is still possible.

Single-threaded UCT samples increasingly many replies on revisits. Playouts mix nearby tactics and scattered candidates. A path is at most 24 tree moves plus 48 rollout moves. The area sign supplies a noisy value at the cutoff. Only the root checks for a real pass when no useful candidate remains. This can overlook invasions and defensive connections. There is no proof of life, ladder reading, pondering or tree reuse.

The final choice uses a win fraction pulled toward 0.5 for small samples, with a bounded root preference. Variation is uniform within the level's window of the top adjusted value. The integer generator restarts from the seed, board hash and ply. For repeatability, fix the seed, history, build, simulation and memory limits, and allow enough time for all simulations. Floating-point and timing differences across machines can change moves.

## Verification commands

```sh
cmake -S . -B build-san -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSANITIZE=ON
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
./build/practice-bench latency
./build/practice-bench games
./build/practice-bench holdout
./build/practice-bench levels
./build/practice-stress
python3 bench/presets.py ./build/practice-gtp
```

Use a release build for measurements. The optional second bench argument sets the incremental peak RSS target in MiB, default 64. The bench exits with code 2 on a measured excess. macOS and Linux use process high-water marks. Other platforms report −1. The memory target is a measurement gate, separate from arena enforcement. The games command prints move logs, including a start flag for two preset opposite-corner stones. The games bench fails if a game exceeds twice the board area in moves, starts passing before one third of the area, exceeds ten passes, or crosses broad cleanup limits. These are smoke thresholds. The holdout mode uses a second set of five seeds for each size. The levels mode compares 256 simulations with normal settings. Stress exercises long histories, overlapping handles and cancellation. The presets script plays three color-swapped pairs at normal budgets.

### CI recipes, unverified here

For Linux with GCC or Clang, run the CMake release and sanitizer commands above with Python 3 installed. For Windows with Visual Studio 2022 and Python 3 on PATH, use a Developer PowerShell.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## License and optional attribution

Go Practice Engine is free and open-source software under the [MIT License](LICENSE). You are welcome to use, modify, redistribute, or integrate it into personal and commercial projects.

If you use this engine, a credit or a link to the original project is appreciated and encouraged, but **not required** as a separate attribution in your app, website, or documentation. For example: [Powered by Go Practice Engine](https://github.com/kuyo-work/go-practice-engine).

This recommendation does not add any license conditions. The copyright and license notices required by the MIT License must still be retained in copies or substantial portions of the software.

**日本語:** 本エンジンはMITライセンスのもとで、個人利用・商用利用を問わず自由に利用、改変、再配布できます。利用する際は、出典の明記や本リポジトリへのリンクを推奨しますが、アプリの画面やWebサイト、ドキュメントへの追加クレジットは必須ではありません。これはMITライセンスの条件を追加するものではなく、同ライセンスに基づく著作権表示とライセンス文の保持は必要です。

## Feedback and packaging

There is no telemetry. Use the host's feedback channel or this repository's [Issues page](https://github.com/kuyo-work/go-practice-engine/issues) with the [report template](.github/ISSUE_TEMPLATE/practice.md). Include the relevant board and move sequence without personal details. Human judgments of comfort, difficulty and naturalness remain unverified.

Run `python3 tools/package.py` to create a local source ZIP and SHA-256 digest under `dist/`. The allowlist excludes builds, internal notes, review material and logs. The archive contains the public source and documentation only.

## Provenance

The rules, features, constants, search, generator, test oracle and fixtures were written for this project from its design brief. No third-party engine implementation, pattern table, weights or game collection was imported. Distributed under the [MIT License](LICENSE).

Conceptual and protocol references include the [GTP v2 draft](https://www.lysator.liu.se/~gunnar/gtp/gtp2-spec-draft2/gtp2-spec.html), [Gelly and Silver on UCT and RAVE](https://research.google/pubs/monte-carlo-tree-search-and-rapid-action-value-estimation-in-computer-go/), Gelly et al., *Modification of UCT with Patterns in Monte-Carlo Go* (2006, bibliographic reference only), [Wu on self-play](https://arxiv.org/abs/1902.10565) and [Tromp's concise rules](https://github.com/tromp/tromp.github.io/blob/master/go.html).
