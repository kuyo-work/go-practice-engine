#include "core.hpp"
#include <algorithm>
#include <cmath>

namespace practice {
void Position::set(int p, int color) {
    auto key = [p](uint64_t c) -> uint64_t {
        if (!c) return 0;
        uint64_t v = (3*p + c) * 0x9e3779b97f4a7c15ULL;
        v ^= v >> 29;
        v *= 0xd6e8feb86659fd93ULL;
        return v ^ (v >> 32);
    };
    hash ^= key(board[p]) ^ key(color);
    board[p] = uint8_t(color);
}

Game::Game(int side, bool positional, bool allow)
    : n(side), area(n*n), superko(positional), suicide(allow), history(1) {
    heads[0] = 1;
    for (int p = 0; p < area; ++p) {
        auto &a = near[p];
        for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) {
            int x = p%n + dx, y = p/n + dy;
            if (x < 0 || x >= n || y < 0 || y >= n) continue;
            if (dx && dy) a.diag[a.corners++] = x+n*y;
            else if (dx || dy) a.adj[a.count++] = x+n*y;
        }
    }
}

void Game::group(const Cells &b, int p, Group &out) const {
    Cells seen{};
    seen[p] = 1;
    out.size = 1;
    out.liberties = 0;
    out.points[0] = p;
    for (int i = 0; i < out.size; ++i) {
        const auto &a = near[out.points[i]];
        for (int j = 0; j < a.count; ++j) {
            int q = a.adj[j];
            if (seen[q]) continue;
            seen[q] = 1;
            if (b[q] == b[p]) out.points[out.size++] = q;
            else if (!b[q]) {
                ++out.liberties;
                out.liberty = q;
            }
        }
    }
}

int Game::setup(const uint8_t *b, int color) {
    if (color != 1 && color != 2) return GP_INVALID;
    Position start;
    start.turn = color;
    for (int p = 0; p < area; ++p) {
        if (b[p] > 2) return GP_INVALID;
        start.set(p, b[p]);
    }
    Cells seen{};
    for (int p = 0; p < area; ++p) if (b[p] && !seen[p]) {
        Group g;
        group(start.board, p, g);
        if (!g.liberties) return GP_INVALID;
        for (int i = 0; i < g.size; ++i) seen[g.points[i]] = 1;
    }
    history.assign(1, start);
    heads.fill(0);
    heads[start.hash % heads.size()] = 1;
    return GP_OK;
}

int Game::handicap(int k) {
    if (k < 2 || k > 9 || ply() || now().board != Cells{}) return GP_INVALID;
    int l = n == 9 ? 2 : 3, h = n-1-l, m = n/2;
    int points[] = {l+n*l, h+n*h, l+n*h, h+n*l, l+n*m, h+n*m, m+n*l, m+n*h, m+n*m};
    Cells b{};
    for (int i = 0; i < k; ++i)
        b[i == k-1 && k >= 5 && k%2 ? points[8] : points[i]] = 1;
    return setup(b.data(), 2);
}

int Game::tryMove(int c, int p, Position &next, Features &f) const {
    const auto &s = now();
    if (p < GP_PASS || p >= area || (c != 1 && c != 2)) return GP_INVALID;
    if (s.passes == 2) return GP_FINISHED;
    if (ply() >= GP_MAX_PLIES && p != GP_PASS) return GP_LIMIT;
    if (p != GP_PASS && s.board[p]) return GP_OCCUPIED;
    next = s;
    next.turn = 3-c;
    next.last = p;
    if (p == GP_PASS) {
        ++next.passes;
        return GP_OK;
    }
    next.passes = 0;
    const auto &a = near[p];
    Cells seen{};
    Group g;
    f.eye = true;
    for (int j = 0; j < a.count; ++j) {
        int q = a.adj[j];
        if (s.board[q] != c) f.eye = false;
        if (!s.board[q] || seen[q]) continue;
        group(s.board, q, g);
        for (int i = 0; i < g.size; ++i) seen[g.points[i]] = 1;
        if (s.board[q] == c) {
            ++f.allies;
            if (g.liberties == 2) f.fragile = true;
            if (g.liberties == 1) f.saved += g.size;
        } else {
            ++f.opponents;
            if (g.liberties == 1) {
                f.taken += g.size;
                for (int i = 0; i < g.size; ++i) next.set(g.points[i], 0);
            } else if (g.liberties == 2) ++f.threats;
        }
    }
    if (f.eye) {
        int bad = 0;
        for (int j = 0; j < a.corners; ++j) bad += s.board[a.diag[j]] == 3-c;
        f.eye = bad <= (a.count == 4 ? 1 : 0);
    }
    next.set(p, c);
    group(next.board, p, g);
    f.libs = g.liberties;
    f.size = g.size;
    if (f.libs < 2) f.saved = 0;
    if (!f.libs) {
        if (!suicide) return GP_SUICIDE;
        for (int i = 0; i < g.size; ++i) next.set(g.points[i], 0);
    }
    // Hashes only filter comparisons. Passes bypass repetition checks.
    auto equal = [&](const Position &old) {
        return old.hash == next.hash && old.board == next.board;
    };
    if (superko) {
        for (auto i = heads[next.hash % heads.size()]; i; i = history[i-1].previous)
            if (equal(history[i-1])) return GP_REPEAT;
    } else if (ply() && equal(history[ply()-1])) return GP_REPEAT;
    return GP_OK;
}

int Game::play(int c, int p, bool commit, bool strict) {
    if (c != 1 && c != 2) return GP_INVALID;
    if (strict && c != now().turn) return GP_TURN;
    Position next;
    Features f;
    int rc = tryMove(c, p, next, f);
    if (!rc && commit) {
        auto &head = heads[next.hash % heads.size()];
        next.previous = head;
        history.push_back(next);
        head = uint16_t(history.size());
    }
    return rc;
}

void Game::rewind(int target) {
    while (ply() > target) {
        heads[now().hash % heads.size()] = now().previous;
        history.pop_back();
    }
}

double Game::score(uint8_t *owners, uint16_t *regions) const {
    const auto &b = now().board;
    double margin = -komi;
    Cells seen{};
    for (int p = 0; p < area; ++p) {
        if (seen[p]) continue;
        Group g;
        group(b, p, g);
        int border = 0;
        for (int i = 0; i < g.size; ++i) {
            int q = g.points[i];
            seen[q] = 1;
            const auto &a = near[q];
            for (int j = 0; j < a.count; ++j) border |= b[a.adj[j]];
        }
        int owner = b[p] ? b[p] : border == 3 ? 0 : border;
        margin += owner == 1 ? g.size : owner == 2 ? -g.size : 0;
        if (regions) for (int i = 0; i < g.size; ++i) regions[g.points[i]] = uint16_t(g.size);
        if (owners) for (int i = 0; i < g.size; ++i) owners[g.points[i]] = uint8_t(owner);
    }
    return margin;
}
}

extern "C" {
uint32_t gp_version() { return GP_ABI_VERSION; }
gp_engine *gp_create(uint32_t version, int32_t n, int32_t ko, int32_t suicide) {
    if (version != GP_ABI_VERSION || (n != 9 && n != 13 && n != 19) ||
        (ko != 0 && ko != 1) || (suicide != 0 && suicide != 1)) return nullptr;
    try { return new gp_engine(n, ko, suicide); } catch (...) { return nullptr; }
}
void gp_destroy(gp_engine *e) { delete e; }
int32_t gp_komi(gp_engine *e, double k) {
    if (!e || !std::isfinite(k) || std::abs(k) > 1000) return GP_INVALID;
    e->game.komi = k;
    return GP_OK;
}
int32_t gp_get_state(const gp_engine *e, gp_state *out) {
    if (!e || !out) return GP_INVALID;
    const auto &g = e->game;
    *out = {g.n, g.now().turn, g.now().passes, g.ply(), g.komi};
    return GP_OK;
}
int32_t gp_board(const gp_engine *e, uint8_t *b, uint32_t len) {
    if (!e || !b || len < uint32_t(e->game.area)) return GP_INVALID;
    std::copy_n(e->game.now().board.begin(), e->game.area, b);
    return GP_OK;
}
int32_t gp_setup(gp_engine *e, const uint8_t *b, uint32_t len, int32_t c) {
    if (!e || !b || len < uint32_t(e->game.area)) return GP_INVALID;
    try { return e->game.setup(b, c); } catch (...) { return GP_INTERNAL; }
}
int32_t gp_handicap(gp_engine *e, int32_t k) {
    if (!e) return GP_INVALID;
    try { return e->game.handicap(k); } catch (...) { return GP_INTERNAL; }
}
int32_t gp_legal(const gp_engine *e, int32_t c, int32_t p) {
    if (!e) return GP_INVALID;
    if (c != 1 && c != 2) return GP_INVALID;
    if (c != e->game.now().turn) return GP_TURN;
    practice::Position next;
    practice::Features f;
    return e->game.tryMove(c, p, next, f);
}
int32_t gp_play(gp_engine *e, int32_t c, int32_t p) {
    if (!e) return GP_INVALID;
    try { return e->game.play(c, p); } catch (...) { return GP_INTERNAL; }
}
int32_t gp_undo(gp_engine *e) {
    if (!e) return GP_INVALID;
    if (!e->game.ply()) return GP_NO_UNDO;
    e->game.rewind(e->game.ply()-1);
    return GP_OK;
}
int32_t gp_dead_candidates(const gp_engine *e, uint8_t *flags, uint32_t len) {
    if (!e || !flags || len < uint32_t(e->game.area)) return GP_INVALID;
    const auto &game = e->game;
    const auto &b = game.now().board;
    practice::Cells seen{};
    std::fill_n(flags, game.area, GP_UNKNOWN);
    for (int p = 0; p < game.area; ++p) if (b[p] && !seen[p]) {
        practice::Group g;
        game.group(b, p, g);
        for (int j = 0; j < g.size; ++j) {
            seen[g.points[j]] = 1;
            if (g.liberties == 1) flags[g.points[j]] = GP_LOW_CONFIDENCE;
        }
    }
    return GP_OK;
}
int32_t gp_area(const gp_engine *e, double *margin, uint8_t *owners, uint32_t len) {
    if (!e || !margin || (owners ? len < uint32_t(e->game.area) : len != 0)) return GP_INVALID;
    *margin = e->game.score(owners);
    return GP_OK;
}
}
