#include "practice.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <set>

using Board = std::array<uint8_t,361>;
static gp_result choose(gp_engine *e, int level, int seed, int ms=5000) {
    static uint64_t id=0;
    gp_state before{},after{};
    gp_options o;
    gp_result r{};
    CHECK(!gp_get_state(e,&before) && !gp_defaults(level,&o));
    o.seed=seed;
    o.simulations=64;
    o.milliseconds=ms;
    CHECK(!gp_search(e,++id,&o,&r) && !gp_legal(e,before.turn,r.move));
    CHECK(!gp_get_state(e,&after) && before.plies==after.plies && before.turn==after.turn);
    return r;
}

static void openRegion() {
    auto e=gp_create(1,9,GP_SIMPLE_KO,0);
    Board b{};
    for (int p=0;p<81;p++) if (p%9<=4 && p!=3) b[p]=p%9==4?1:2;
    CHECK(!gp_setup(e,b.data(),81,2));
    int count=0;
    for (int p=0;p<81;p++) count+=!gp_legal(e,2,p);
    CHECK(count==36);
    for (int level=1;level<=5;level++) {
        auto r=choose(e,level,42);
        CHECK(r.completed==64 && r.move>=0 && r.move%9>4);
    }
    gp_destroy(e);
}

static void sizes(int n) {
    auto e=gp_create(1,n,1,0);
    Board b{};
    int m=n/2;
    int third=0, fourth=0;
    std::set<int> starts;
    for (int level=1;level<=5;level++) for (int seed=1;seed<=20;seed++) {
        int p=choose(e,level,seed).move;
        CHECK(p>=0);
        int x=std::min(p%n,n-1-p%n), y=std::min(p/n,n-1-p/n);
        CHECK(std::min(x,y)>=2 && std::max(x,y)<=5);
        third+=x==2 && y==2;
        fourth+=std::min(x,y)==3;
        starts.insert(p);
    }
    printf("%d opening unique=%zu 3-3=%d fourth=%d\n",n,starts.size(),third,fourth);
    CHECK(third && starts.size()>=4 && (n==9 || fourth));
    for (int c:{1,2}) {
        // Both colors face the same atari from the opposite side of the board.
        b={};
        b[n*n-n]=3-c;
        b[n*n-n+1]=c;
        for (int side:{c,3-c}) {
            CHECK(!gp_setup(e,b.data(),b.size(),side));
            for (int level=1;level<=5;level++) for (int ms:{0,5000}) {
                auto r=choose(e,level,17,ms);
                CHECK(r.move==n*n-2*n && (ms || (!r.completed && r.stop==GP_TIME)));
            }
        }
        // Two living walls, each backing onto a narrow strip with eye space.
        b={};
        for (int y=0;y<n;y++) {
            b[y*n+m-1]=1;
            b[y*n+m+1]=2;
            b[y*n+m]=y<m?1:2;
            // Partition the strips so no large vacant regions remain.
            if (y%3==2) for (int x=0;x<n;x++) b[y*n+x]=x<m?1:x>m?2:b[y*n+x];
        }
        CHECK(!gp_setup(e,b.data(),b.size(),c));
        for (int l=1;l<=5;l++) CHECK(choose(e,l,77).move==GP_PASS);
        // Last shared point is worth playing regardless of komi.
        b[m*n+m]=0;
        CHECK(!gp_setup(e,b.data(),b.size(),c));
        for (int k:{-50,50}) {
            CHECK(!gp_komi(e,k));
            for (int l=1;l<=5;l++) CHECK(choose(e,l,77).move==m*n+m);
        }
        CHECK(!gp_komi(e,7.5));
    }
    gp_destroy(e);
}

int main() {
    openRegion();
    for (int n:{9,13,19}) sizes(n);
}
