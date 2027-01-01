# Changelog

## 0.2.0-rc.1 · source release candidate

- Reconsider open regions bordered by one color, vulnerable connections, supported cuts and single-stone throw-ins with a verified recapture. Check atari liberties before a zero-time fallback.
- Include third- and fourth-line openings and account for spacing from friendly and opposing stones. Increase the first two simulation budgets and narrow variation across levels.
- Index positional history, verify exact boards on hash matches, and restore the index on undo.
- Preserve ABI version 1 and all existing numeric codes. Hosts must tolerate the new stop reason GP_CAP_PASS and up to two extra pass plies. Invalid colors now return GP_INVALID. Failed tree replay reports GP_INTERNAL. The CLI distinguishes finished games and the history limit.
- Add SwiftPM XCTest, C++-only production configuration, candidate inspection, completion gates, stress tests and paired preset runs. See [verification](VERIFICATION.md) for comparisons and limits.

## 0.1.0 · internal prototype

Initial C++17 practice engine, C API, GTP v2 subset, CMake and SwiftPM builds, tests and benchmarks.
