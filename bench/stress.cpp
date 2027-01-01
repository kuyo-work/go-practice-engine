#include "practice.h"
#include "../tests/check.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;
static double elapsed(Clock::time_point t) {
    return std::chrono::duration<double,std::milli>(Clock::now()-t).count();
}

static void checkpoint(gp_engine *e, uint64_t &id, int ply, int ms) {
    gp_options o;
    gp_defaults(5,&o);
    o.milliseconds=ms;
    std::vector<double> times;
    std::vector<unsigned> completed;
    gp_state s;
    CHECK(!gp_get_state(e,&s) && s.plies==ply);
    for (int j=0;j<5;++j) {
        o.seed=42+j;
        gp_result r;
        auto t=Clock::now();
        CHECK(!gp_search(e,++id,&o,&r));
        times.push_back(elapsed(t));
        CHECK(!gp_legal(e,s.turn,r.move));
        CHECK(r.stop==(ply==GP_MAX_PLIES ? GP_CAP_PASS : GP_TIME));
        completed.push_back(r.completed);
    }
    std::sort(times.begin(),times.end());
    std::sort(completed.begin(),completed.end());
    printf("ply=%d ms=%d p50=%.3f max=%.3f completed=%u\n",ply,ms,times[2],times.back(),completed[2]);
    CHECK(times.back() < ms+50);
}

int main() {
    uint64_t id=0;
    auto e=gp_create(1,19,GP_POSITIONAL_SUPERKO,0);
    std::mt19937 rng(20270101);
    for (int i=0;i<=1000;++i) {
        if (i==0 || i==300 || i==1000) {
            checkpoint(e,id,i,0);
            checkpoint(e,id,i,100);
        }
        if (i==1000) break;
        int off=rng()%361, p=-1, c=1+i%2;
        for (int j=0;j<361;++j) if (!gp_legal(e,c,(off+j)%361)) {
            p=(off+j)%361;
            break;
        }
        CHECK(p>=0 && !gp_play(e,c,p));
    }
    gp_options o;
    gp_defaults(5,&o);
    o.simulations=10000000;
    o.milliseconds=60000;
    for (int delay:{0,8,400}) {
        double worst=0;
        int trials=delay==400?3:20;
        for (int j=0;j<trials;++j) {
            gp_result r{};
            r.move=-9;
            ++id;
            std::thread worker([&]{CHECK(gp_search(e,id,&o,&r)==GP_CANCELLED);});
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
            CHECK(!gp_cancel(e,id-1));
            auto t=Clock::now();
            while (!gp_cancel(e,id)) {
                CHECK(elapsed(t)<250);
                std::this_thread::yield();
            }
            worker.join();
            worst=std::max(worst,elapsed(t));
            CHECK(r.move==-9 && !gp_cancel(e,id));
        }
        printf("cancel delay=%d samples=%d worst_ms=%.3f\n",delay,trials,worst);
        CHECK(worst<50);
    }
    // Large reservations need not become resident memory. Exercise two
    // independent engines, followed by many short-lived allocations.
    auto other=gp_create(1,19,GP_POSITIONAL_SUPERKO,0);
    o.milliseconds=100;
    gp_result a,b;
    ++id;
    std::thread parallel([&]{CHECK(!gp_search(other,1,&o,&b));});
    CHECK(!gp_search(e,id,&o,&a));
    parallel.join();
    CHECK(a.arena_reserved==o.arena_bytes && b.arena_reserved==o.arena_bytes);
    printf("two reserved=%u used=%u\n",a.arena_reserved+b.arena_reserved,a.arena_used+b.arena_used);
    o.milliseconds=10;
    for (int i=0;i<20;++i) CHECK(!gp_search(other,2+i,&o,&b));
    gp_destroy(other);
    gp_state s;
    CHECK(!gp_get_state(e,&s) && s.plies==1000);
    gp_destroy(e);
    e=gp_create(1,9,GP_SIMPLE_KO,0);
    std::array<uint8_t,81> stones{};
    for (int x:{1,4,7}) {
        int q=9+x,p=q+9,c=x==4?1:2;
        stones[q]=stones[p-1]=stones[p+1]=stones[p+9]=c;
        stones[q-1]=stones[q+1]=stones[q-9]=3-c;
    }
    for (int j=0;j<100;++j) {
        CHECK(!gp_setup(e,stones.data(),81,1));
        for (int i=0;i<GP_MAX_PLIES;++i) {
            if (j==0 && i==GP_MAX_PLIES-1) checkpoint(e,id,i,0);
            CHECK(!gp_play(e,1+i%2,(i%6<3?18:9)+1+3*(i%3)));
        }
        if (!j) checkpoint(e,id,GP_MAX_PLIES,0);
        CHECK(!gp_play(e,1,-1) && !gp_play(e,2,-1));
    }
    gp_destroy(e);
    puts("100 full histories with reset and pass reserve passed");
}
