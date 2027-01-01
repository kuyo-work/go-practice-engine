#pragma once
#include "core.hpp"
#include <chrono>

namespace practice {
using Clock = std::chrono::steady_clock;
struct Random {
    uint64_t state;
    uint32_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        uint64_t x = state ^ (state >> 23);
        return uint32_t((x * 0x9e3779b97f4a7c15ULL) >> 32);
    }
    int pick(int n) { return int((uint64_t(next()) * n) >> 32); }
};

struct Choice {
    int p, prior;
    uint32_t tie;
    int node = -1;
    double value = 0;
};

// Private root list, also inspected by candidate-retention tests.
struct Root {
    Choice choices[Max];
    int count = 0;
    void collect(Game &g, int side, Random &rng, const std::atomic<uint64_t> &active,
                 Clock::time_point deadline);
};
}
