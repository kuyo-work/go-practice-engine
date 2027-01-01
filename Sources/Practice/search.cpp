#include "policy.hpp"
#include <algorithm>
#include <cmath>
#include <memory>

namespace practice {
namespace {
struct Node {
    int move, first, sibling, children, visits;
    double wins; // From the point of view of the player who moved here.
};
int tactics(const Features &f) {
    if (f.taken) return 100 + 10*std::min(f.taken, 6) + std::min(f.libs, 3);
    if (f.saved) return 92 + 10*std::min(f.saved, 6);
    if (!f.libs || f.eye) return -150;
    if (f.libs == 1) return -70 - std::min(15, f.size);
    return 0;
}

// Local connections, diagonal support, and pressure. Opening space is
// evaluated for every intersection, regardless of the previous move.
int prior(const Game &g, int c, int p, const Features &f, bool opening) {
    int t = tactics(f);
    if (t) return t;
    const auto &b = g.now().board;
    const auto &a = g.near[p];
    int friends = 0, enemies = 0, support = 0;
    for (int i = 0; i < a.count; ++i) {
        friends += b[a.adj[i]] == c;
        enemies += b[a.adj[i]] == 3-c;
    }
    for (int i = 0; i < a.corners; ++i) support += b[a.diag[i]] == c;
    int x = p%g.n, y = p/g.n;
    int dx = std::min(x,g.n-1-x), dy = std::min(y,g.n-1-y);
    int edge = std::min(dx,dy);
    int shape = 3*f.threats + 2*(friends && enemies) + 2*(support==1)
                + std::min(4,f.libs);
    if (!opening) {
        // Count separate chains, not two neighbors on the same wall.
        if (f.allies>=2) shape+=2;
        else if (friends>=2 && !enemies) shape-=3;
        // An unsupported cut can strand the new stone in two liberties.
        if (f.opponents>=2 && (support || friends)) shape+=2;
        if (f.libs==2 && !friends && enemies && !support) shape-=4;
        return shape - (edge==0 ? 5 : edge==1 ? 2 : 0);
    }

    int ally=10, enemy=10;
    for (int q=0; q<g.area; ++q) if (b[q]) {
        int dist=std::abs(x-q%g.n)+std::abs(y-q/g.n);
        int &nearest=(b[q]==c ? ally : enemy);
        nearest=std::min(nearest,dist);
    }
    // Spread along the third and fourth lines. Allow approaches and
    // extensions instead of maximizing distance from every existing stone.
    int near=std::min(ally,enemy);
    int line=edge<2 ? 10*(2-edge) : 6*std::max(0,edge-3);
    int corner=2*std::max(0,std::max(dx,dy)-3);
    int relation=(ally==4 || ally==5 ? 2 : 0) + (enemy==3 ? 2 : 0);
    if (g.n==9 && edge==3) line+=2;
    return shape + 2*std::min(near,5) + relation - line - corner - 6*(near<3);
}

// Test one concrete response to a throw-in. This proves the recapture
// sequence if taken, without assuming that the opponent must cooperate.
bool snapback(Game &g, int side, int p) {
    int start = g.ply();
    if (g.play(side,p,true,false)) throw GP_INTERNAL;
    Group group;
    g.group(g.now().board,p,group);
    bool gains = false;
    if (!g.play(3-side,group.liberty)) {
        Position next;
        Features f;
        gains = !g.tryMove(side,p,next,f) && f.taken>group.size;
    }
    g.rewind(start);
    return gains;
}
}

void Root::collect(Game &g, int side, Random &rng, const std::atomic<uint64_t> &active,
                   Clock::time_point deadline) {
    count = 0;
    g.history.reserve(g.history.size()+96);
    const auto &b = g.now().board;
    int stones = g.area - int(std::count(b.begin(), b.begin()+g.area, 0));
    bool opening = stones < g.n-2;
    Cells owners{};
    uint16_t regions[Max]{};
    g.score(owners.data(),regions);

    // Evaluate the liberties of threatened chains first, even at zero time.
    Cells seen{}, urgent{};
    for (int p=0; p<g.area; ++p) if (b[p] && !seen[p]) {
        Group group;
        g.group(b,p,group);
        for (int j=0; j<group.size; ++j) seen[group.points[j]]=1;
        if (group.liberties==1) urgent[group.liberty]=1;
    }
    int offset = opening ? (g.n+1)*(g.n==9 ? 2 : 3) : 0;
    Choice probe{-1,0,0}, cut{-1,0,0};
    for (int wave=1; wave>=0; --wave) {
        for (int i=0; i<g.area; ++i) {
            if (!active.load()) return;
            if (!wave && count && Clock::now() >= deadline) break;
            int p=(i+offset)%g.area;
            if (b[p] || urgent[p]!=wave) continue;
            Position next;
            Features f;
            if (g.tryMove(side,p,next,f)) continue;
            int value=prior(g,side,p,f,opening);
            if (!f.taken && !f.saved) {
                // Pass has zero local gain. Value shared liberties, real
                // connections under pressure, and space to establish a group.
                bool defend = f.allies>=2 && f.fragile && f.libs>=3;
                bool open = regions[p]>g.area/4 && stones<g.area/2;
                bool invade = owners[p]==3-side && regions[p]>=24 && f.libs==4;
                if (invade) {
                    const auto &a=g.near[p];
                    for (int j=0;j<a.corners;++j) if (b[a.diag[j]]) invade=false;
                }
                if (f.libs==1 && f.size==1 && f.threats && snapback(g,side,p)) {
                    value=101;
                } else if (defend) {
                    value=14;
                } else if (f.eye || f.libs<2) {
                    continue;
                } else if (owners[p] && !open && !invade) {
                    // Reserve a low-priority probe in unsettled early fights.
                    // A speculative invasion alone never postpones two passes.
                    if (owners[p]!=side && regions[p]>=4 && stones<g.area/3 &&
                        (probe.p<0 || value>probe.prior))
                        probe={p,value,rng.next()};
                    continue;
                } else if (invade && !open) {
                    value=5;
                }
            }
            if (f.opponents>=2 && f.libs>=2 && value<100 && (cut.p<0 || value>cut.prior))
                cut={p,value,0};
            choices[count++]={p,value,rng.next()};
        }
    }
    if (!count) return;
    std::sort(choices,choices+count,[](const Choice &a,const Choice &b) {
        return a.prior!=b.prior ? a.prior>b.prior : a.tie<b.tie;
    });
    if (choices[0].prior>=100) {
        while (choices[count-1].prior<100) --count;
    } else {
        int band=opening ? 4 : 7;
        while (choices[count-1].prior<choices[0].prior-band) --count;
        count=std::min(count,16);
        if (cut.p>=0 && std::none_of(choices,choices+count,[&](const Choice &a){return a.p==cut.p;})) {
            cut.prior=std::min(cut.prior,choices[0].prior-8);
            choices[count++]=cut;
        }
        if (probe.p>=0) {
            probe.prior=choices[0].prior-12;
            choices[count++]=probe;
        }
    }
}

namespace {
struct Search {
    gp_engine &engine;
    const gp_options &o;
    Clock::time_point deadline;
    Game g;
    int start, side;
    Random rng;
    std::unique_ptr<Node[]> pool;
    int used = 0, capacity = 0;
    Root root;
    gp_result result{GP_PASS, GP_NODES, 0, 0, 0, 0};

    Search(gp_engine &e, int c, const gp_options &options)
        : engine(e), o(options), deadline(Clock::now()+std::chrono::milliseconds(o.milliseconds)),
          g(e.game), start(g.ply()), side(c), rng{o.seed ^ g.now().hash ^ (uint64_t(start)<<32)} {}
    bool stopped() const {
        return !engine.active.load() || Clock::now() >= deadline;
    }

    // Sample around the last move and across the board. Include the last
    // chain's atari liberty even when it lies outside the 3x3 neighborhood.
    int sample() {
        int best = GP_PASS, quality = -1;
        int last = g.now().last, c = g.now().turn;
        auto consider = [&](int p) {
            if (g.now().board[p]) return;
            Position next;
            Features f;
            if (g.tryMove(c,p,next,f)) return;
            int v = tactics(f);
            if (!v) v = 3*f.threats + std::min(f.libs,4) + rng.pick(6);
            if (v > quality) { quality = v; best = p; }
        };
        if (last >= 0) {
            const auto &a = g.near[last];
            for (int i = 0; i < a.count; ++i) {
                int q = a.adj[i];
                if (!g.now().board[q]) consider(q);
                else if (g.now().board[q] == c) {
                    Group group;
                    g.group(g.now().board,q,group);
                    if (group.liberties == 1) consider(group.liberty);
                }
            }
            if (g.now().board[last]) {
                Group group;
                g.group(g.now().board,last,group);
                if (group.liberties == 1) consider(group.liberty);
            }
        }
        for (int i = 0; i < 6; ++i) consider(rng.pick(g.area));
        if (best == GP_PASS) {
            int offset = rng.pick(g.area);
            for (int i = 0; i < std::min(32,g.area) && best==GP_PASS; ++i)
                consider((offset+i)%g.area);
        }
        return best;
    }

    int add(int p) {
        pool[used] = Node{p,-1,-1,0,0,0};
        return used++;
    }
    double uct(int i, double exploration) const {
        const auto &n = pool[i];
        return n.wins/n.visits + exploration/std::sqrt(double(n.visits));
    }
    int rootChild() {
        double best = -1;
        int selected = -1;
        double explore = std::sqrt(1.6*std::log(1.+result.completed));
        for (int j = 0; j < root.count; ++j) {
            auto &a = root.choices[j];
            if (a.node < 0) return a.node = add(a.p);
            double v = uct(a.node,explore) + 0.012*(a.prior-root.choices[0].prior);
            if (v > best) { best = v; selected = a.node; }
        }
        return selected;
    }
    int descend(Node &parent) {
        if (parent.children < 1+std::sqrt(parent.visits)) {
            int p = sample();
            int i = parent.first;
            while (i >= 0 && pool[i].move != p) i = pool[i].sibling;
            if (i < 0) {
                i = add(p);
                pool[i].sibling = parent.first;
                ++parent.children;
                return parent.first = i;
            }
        }
        int selected = -1;
        double best = -1, explore = std::sqrt(1.6*std::log(1.+parent.visits));
        for (int i = parent.first; i >= 0; i = pool[i].sibling) {
            double v = uct(i,explore);
            if (v > best) { best = v; selected = i; }
        }
        return selected;
    }

    bool iteration() {
        g.rewind(start);
        int path[24], depth = 0;
        int index = rootChild();
        while (true) {
            path[depth++] = index;
            if (g.play(depth==1?side:g.now().turn,pool[index].move,true,false)) throw GP_INTERNAL;
            if (!pool[index].visits || depth==24 || g.now().passes==2 || g.ply()==GP_MAX_PLIES) break;
            if (stopped()) return false;
            index = descend(pool[index]);
        }
        for (int i = 0; i < 48 && g.now().passes<2 && g.ply()<GP_MAX_PLIES; ++i) {
            if (stopped()) return false;
            if (g.play(g.now().turn,sample())) throw GP_INTERNAL;
        }
        double margin = g.score() * (side==1 ? 1 : -1);
        double reward = margin>0 ? 1 : margin<0 ? 0 : .5;
        if (stopped()) return false;
        for (int j = 0; j < depth; ++j) {
            Node &node = pool[path[j]];
            ++node.visits;
            node.wins += j%2 ? 1-reward : reward;
        }
        return true;
    }

    void run() {
        root.collect(g,side,rng,engine.active,deadline);
        if (!root.count) { result.stop = GP_SETTLED; return; }
        result.move = root.choices[0].p;
        if (!o.milliseconds || stopped()) { result.stop = GP_TIME; return; }
        capacity = int(std::min<uint32_t>(o.simulations, o.arena_bytes/sizeof(Node)));
        if (capacity) pool.reset(new Node[capacity]);
        result.arena_reserved = uint32_t(capacity*sizeof(Node));
        while (result.completed < o.simulations) {
            if (used >= capacity) { result.stop = GP_ARENA; break; }
            if (stopped() || !iteration()) { result.stop = GP_TIME; break; }
            ++result.completed;
        }
        result.nodes = used;
        result.arena_used = uint32_t(used*sizeof(Node));
        if (!result.completed) return;
        // Shrink tiny samples toward 50% and bound variation by value.
        double best = -1;
        for (int j = 0; j < root.count; ++j) {
            auto &a = root.choices[j];
            a.value = -1;
            if (a.node < 0 || !pool[a.node].visits) continue;
            const auto &n = pool[a.node];
            a.value = (n.wins+6)/(n.visits+12) + .012*(a.prior-root.choices[0].prior);
            best = std::max(best,a.value);
        }
        int eligible = 0;
        for (int j = 0; j < root.count; ++j)
            if (root.choices[j].value >= best-.012*(5-o.level) && !rng.pick(++eligible))
                result.move = root.choices[j].p;
    }
};
}

int query(gp_engine &e, int c, uint64_t id, const gp_options &o, gp_result &out) {
    if (!id || o.abi_version!=GP_ABI_VERSION || o.level<1 || o.level>5 ||
        o.milliseconds>60000 || o.simulations>10000000 || o.arena_bytes>ArenaLimit) return GP_INVALID;
    if (e.game.now().passes==2) return GP_FINISHED;
    if (e.game.ply()>=GP_MAX_PLIES) {
        out = {GP_PASS, GP_CAP_PASS, 0, 0, 0, 0};
        return GP_OK;
    }
    e.active.store(id);
    try {
        Search search(e,c,o);
        search.run();
        int rc = e.game.play(c,search.result.move,false,false);
        if (!e.active.exchange(0)) return GP_CANCELLED;
        if (rc) return GP_INTERNAL;
        out = search.result;
        return GP_OK;
    } catch (...) {
        return e.active.exchange(0) ? GP_INTERNAL : GP_CANCELLED;
    }
}
}
extern "C" {
int32_t gp_defaults(uint32_t level, gp_options *out) {
    if (!out || level < 1 || level > 5) return GP_INVALID;
    const uint32_t ms[] = {100,300,800,1200,1800};
    const uint32_t sims[] = {512,2400,16000,24000,32000};
    *out = {GP_ABI_VERSION,level,ms[level-1],sims[level-1],practice::ArenaLimit,42};
    return GP_OK;
}
int32_t gp_search(gp_engine *e, uint64_t id, const gp_options *o, gp_result *out) {
    if (!e || !o || !out) return GP_INVALID;
    return practice::query(*e,e->game.now().turn,id,*o,*out);
}
int32_t gp_cancel(gp_engine *e, uint64_t id) {
    return e && id && e->active.compare_exchange_strong(id,0);
}
}
