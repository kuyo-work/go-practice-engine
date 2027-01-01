#pragma once
#include "practice.h"
#include <array>
#include <atomic>
#include <vector>

namespace practice {
constexpr int Max = 361;
using Cells = std::array<uint8_t, Max>;
struct Position {
    Cells board{};
    uint64_t hash = 0;
    int turn = GP_BLACK, passes = 0, last = GP_PASS;
    uint16_t previous = 0; // one-based predecessor in this hash bucket
    void set(int p, int color);
};
struct Near {
    int adj[4], diag[4], count = 0, corners = 0;
};
struct Group {
    int points[Max], size = 0, liberties = 0, liberty = -1;
};
struct Features {
    int taken = 0, saved = 0, libs = 0, size = 0, threats = 0;
    int allies = 0, opponents = 0;
    bool eye = false, fragile = false;
};
struct Game {
    int n, area;
    bool superko, suicide;
    double komi = 7.5;
    std::array<Near, Max> near{};
    std::vector<Position> history;
    std::array<uint16_t,1024> heads{};
    void rewind(int target);
    Game(int side, bool positional, bool allow);
    const Position &now() const { return history.back(); }
    int ply() const { return int(history.size()) - 1; }
    void group(const Cells &b, int p, Group &out) const;
    int setup(const uint8_t *b, int color);
    int handicap(int k);
    // Core simulation and GTP may explicitly select a side. C play enforces turn.
    int tryMove(int color, int p, Position &next, Features &f) const;
    int play(int color, int p, bool commit = true, bool strict = true);
    double score(uint8_t *owners = nullptr, uint16_t *regions = nullptr) const;
};
constexpr uint32_t ArenaLimit = 32u << 20;
}
struct gp_engine {
    practice::Game game;
    std::atomic<uint64_t> active{0};
    gp_engine(int n, bool ps, bool suicide) : game(n, ps, suicide) {}
};
namespace practice {
int query(gp_engine &engine, int color, uint64_t request, const gp_options &o, gp_result &result);
}
