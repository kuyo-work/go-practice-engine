#include "policy.hpp"
#include "check.h"
#include <algorithm>
#include <initializer_list>

using namespace practice;
static Root inspect(gp_engine *e, int seed) {
    gp_state s;
    CHECK(!gp_get_state(e,&s));
    Game copy=e->game;
    Random rng{uint64_t(seed)^copy.now().hash};
    std::atomic<uint64_t> active{1};
    Root root{};
    root.collect(copy,s.turn,rng,active,Clock::time_point::max());
    CHECK(copy.ply()==s.plies && copy.now().board==e->game.now().board && copy.heads==e->game.heads);
    for (int i=0;i<root.count;++i) CHECK(!gp_legal(e,s.turn,root.choices[i].p));
    return root;
}
static bool kept(const Root &root,int p) {
    return std::any_of(root.choices,root.choices+root.count,[p](const Choice &a){return a.p==p;});
}
int main() {
    for (int n:{9,13,19}) {
        auto e=gp_create(1,n,1,0);
        Cells b{};
        for (int p:{2,n+2,2*n,2*n+1}) b[p]=1;
        b[1]=b[n+1]=2;
        CHECK(!gp_setup(e,b.data(),n*n,1));
        CHECK(kept(inspect(e,42),0));
        // A1 is self-atari. After White takes at A2, A1 captures three.
        CHECK(!gp_play(e,1,0) && !gp_play(e,2,n) && !gp_play(e,1,0));
        CHECK(!gp_board(e,b.data(),b.size()) && b[0]==1 && !b[1] && !b[n] && !b[n+1]);
        b={};
        b[3+3*n]=b[5+3*n]=1;
        int offset=n==19 ? 8 : n-4;
        for (int x=0;x<4;x++) for (int y=0;y<4;y++) b[offset+x+n*(offset+y)]=1;
        for (int c:{1,2}) {
            CHECK(!gp_setup(e,b.data(),n*n,c));
            CHECK(kept(inspect(e,17),4+3*n));
        }
        if (n==9) {
            b={};
            for (int p:{2,11,18,19,20}) b[p]=1;
            b[24]=b[60]=2;
            CHECK(!gp_setup(e,b.data(),81,2));
            auto root=inspect(e,42);
            CHECK(kept(root,0)||kept(root,1)||kept(root,9)||kept(root,10));
        }
        gp_destroy(e);
    }
}
