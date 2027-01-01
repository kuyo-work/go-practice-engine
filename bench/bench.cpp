#include "practice.h"
#include "../tests/check.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif
using Clock=std::chrono::steady_clock;
static double elapsed(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
static double peakMiB() {
#if defined(__APPLE__) || defined(__linux__)
    rusage usage{};
    CHECK(!getrusage(RUSAGE_SELF,&usage));
#ifdef __APPLE__
    return usage.ru_maxrss/1048576.;
#else
    return usage.ru_maxrss/1024.;
#endif
#else
    return -1;
#endif
}
static std::string vertex(int p,int n) {
    return p<0 ? "pass" : std::string(1,"ABCDEFGHJKLMNOPQRST"[p%n])+std::to_string(p/n+1);
}
static double percentile(std::vector<double> values, double q) {
    std::sort(values.begin(),values.end());
    return values[size_t(std::ceil(values.size()*q))-1];
}
static void selfplay(int n,int a,int b,int seed,int start) {
    gp_engine *e=gp_create(1,n,1,0);
    gp_state s{};
    CHECK(e);
    int d=n==9?2:3;
    if (start) {
        CHECK(!gp_play(e,1,d+n*d) && !gp_play(e,2,n*n-1-d-n*d));
    }
    std::cout<<"size="<<n<<" levels="<<a<<":"<<b<<" seed="<<seed<<" start="<<start<<" |";
    int first=-1, lead=0, after=0, passes=0, lost=0, atari=0;
    std::array<int,4> recent{-1,-1,-1,-1};
    std::array<uint8_t,361> board{}, flags{};
    int throws=0, answered=0, returns=0, thrown=-1, reply=-1;
    CHECK(!gp_board(e,board.data(),board.size()));
    double score;
    for (int i=0;i<2*n*n;++i) {
        CHECK(!gp_get_state(e,&s));
        if (s.passes==2) break;
        gp_options o;
        int level=s.turn==1?a:b;
        gp_defaults(level,&o);
        o.seed=seed;
        o.milliseconds=5000;
        o.simulations=4+level*3; // compressed budgets for a completion/legality smoke test
        gp_result r;
        CHECK(!gp_search(e,i+1,&o,&r) && !gp_legal(e,s.turn,r.move));
        CHECK(r.stop==GP_NODES || r.stop==GP_SETTLED);
        CHECK(!gp_play(e,s.turn,r.move));
        std::cout<<' '<<vertex(r.move,n);
        if (r.move<0) {
            if (first<0) first=s.plies+1;
            ++passes;
        }
        auto last=board;
        CHECK(!gp_board(e,board.data(),board.size()) && !gp_dead_candidates(e,flags.data(),flags.size()));
        int removed=0;
        for (int p=0;p<n*n;++p) removed+=last[p] && !board[p];
        if (reply>=0 && r.move==reply && removed>=2) ++returns;
        reply=(thrown>=0 && !board[thrown]) ? thrown : -1;
        if (reply>=0) ++answered;
        thrown=-1;
        if (r.move>=0 && flags[r.move]) {
            ++atari;
            if (!removed) { ++throws; thrown=r.move; }
        }
        for (int &p:recent) if (p>=0 && !board[p]) { ++lost; p=-1; }
        recent[i%4]=r.move;
        CHECK(!gp_area(e,&score,nullptr,0));
        if (s.plies>n*n/2 && std::abs(score)>n*n*.20) ++lead;
        if (lead && r.move>=0) ++after;
    }
    CHECK(!gp_get_state(e,&s));
    CHECK(s.passes==2 && first>n*n/3 && passes<=10);
    CHECK(after<=n*n/2 && lost<=n*n/5);
    std::cout<<" | plies="<<s.plies<<" firstPass="<<first<<" finished="<<(s.passes==2)
             <<" rawMargin="<<score<<" movesSinceLargeLead="<<after<<" extraPasses="<<passes-2
             <<" throws="<<throws<<" taken="<<answered<<" snapbacks="<<returns
             <<" lostInFour="<<lost<<" atari="<<atari<<" peakMiB="<<peakMiB()<<std::endl;
    gp_destroy(e);
}
static void latency(int n,int repeats,bool compare) {
    gp_engine *e=gp_create(1,n,1,0);
    gp_options o;
    gp_defaults(3,&o);
    uint64_t id=0;
    gp_result r{};
    int turn=1;
    for (int i=0;i<=n*n*3/5;++i) {
        if (i==0 || i==n*n/3 || i==n*n*3/5) {
            if (compare) {
                // Exact same positions, seeds and rules in both modes.
                for (int fixed:{1,0}) for (int level=1;level<=5;++level) {
                    gp_options preset;
                    gp_defaults(level,&preset);
                    if (fixed) { preset.milliseconds=5000; preset.simulations=256; }
                    auto start=Clock::now();
                    CHECK(!gp_search(e,++id,&preset,&r));
                    auto ms=elapsed(start);
                    CHECK(!gp_legal(e,turn,r.move) && r.completed<=preset.simulations);
                    CHECK(!fixed || r.completed==256);
                    std::cout<<"size="<<n<<" ply="<<i<<" fixed="<<fixed<<" L="<<level
                             <<" move="<<vertex(r.move,n)<<" ms="<<ms<<" stop="<<r.stop
                             <<" completed="<<r.completed<<" nodes="<<r.nodes<<std::endl;
                }
            } else {
                std::vector<double> times;
                uint32_t minSims=o.simulations, maxUsed=0;
                for (int j=0;j<repeats;++j) {
                    auto sample=o;
                    sample.seed=42+j;
                    auto start=Clock::now();
                    CHECK(!gp_search(e,++id,&sample,&r));
                    times.push_back(elapsed(start));
                    CHECK(!gp_legal(e,turn,r.move) && r.move>=0);
                    minSims=std::min(minSims,r.completed);
                    maxUsed=std::max(maxUsed,r.arena_used);
                }
                CHECK(percentile(times,.95)<2000.);
                std::cout<<"size="<<n<<" ply="<<i<<" samples="<<repeats
                         <<" p50ms="<<percentile(times,.5)<<" p95ms="<<percentile(times,.95)
                         <<" maxms="<<percentile(times,1)<<" minSims="<<minSims<<" maxUsed="<<maxUsed
                         <<" reserved="<<r.arena_reserved<<" peakMiB="<<peakMiB()<<std::endl;
            }
        }
        auto quick=o;
        quick.simulations=0;
        quick.seed=77;
        CHECK(!gp_search(e,++id,&quick,&r) && !gp_play(e,turn,r.move));
        turn=3-turn;
    }
    if (compare) { gp_destroy(e); return; }
    std::vector<double> cancel;
    for (int j=0;j<20;++j) {
        ++id;
        std::thread worker([&]{CHECK(gp_search(e,id,&o,&r)==GP_CANCELLED);});
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        auto start=Clock::now();
        while (!gp_cancel(e,id)) {
            CHECK(elapsed(start)<200);
            std::this_thread::yield();
        }
        worker.join();
        cancel.push_back(elapsed(start));
    }
    CHECK(percentile(cancel,.95)<50.);
    std::cout<<"cancel size="<<n<<" samples=20 p50ms="<<percentile(cancel,.5)
             <<" p95ms="<<percentile(cancel,.95)<<" maxms="<<percentile(cancel,1)<<std::endl;
    gp_destroy(e);
}
int main(int argc,char **argv) {
    std::string mode=argc>1?argv[1]:"games";
    if (mode!="games" && mode!="holdout" && mode!="latency" && mode!="levels") return 1;
    double target=64.;
    if (argc>2) {
        char *end;
        target=std::strtod(argv[2],&end);
        if (*end || !(target>0) || !std::isfinite(target)) return 1;
    }
    double initial=peakMiB();
    for (int n:{9,13,19}) {
        if (mode=="latency" || mode=="levels") latency(n,5,mode=="levels");
        else for (int level=1;level<=5;level++) {
            int other=level%5+1;
            int seed=(mode=="holdout"?233:133)+level;
            selfplay(n,level,other,seed,level%2);
            selfplay(n,other,level,seed,level%2);
        }
    }
    double peak=peakMiB();
    std::cout<<"initialMiB="<<initial<<" peakMiB="<<peak<<" targetDeltaMiB="<<target<<std::endl;
    if (initial>=0 && peak-initial>target) return 2;
}
