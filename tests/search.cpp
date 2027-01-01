#include "practice.h"
#include "check.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

int main() {
    for (int n:{9,13,19}) {
        auto e=gp_create(1,n,1,0);
        gp_options o;
        gp_result r{},other{};
        gp_defaults(3,&o);
        o.milliseconds=30000;
        o.simulations=100;
        CHECK(!gp_search(e,1,&o,&r) && r.completed==100 && r.nodes<=100 && r.stop==GP_NODES);
        CHECK(!gp_search(e,2,&o,&other) && other.move==r.move && r.nodes==other.nodes);
        CHECK(!gp_play(e,1,r.move));
        o.simulations=1000000;
        o.milliseconds=10;
        auto start=std::chrono::steady_clock::now();
        CHECK(!gp_search(e,3,&o,&r) && r.stop==GP_TIME && r.move>=0 && !gp_legal(e,2,r.move));
        CHECK(std::chrono::steady_clock::now()-start < std::chrono::seconds(1));
        o.milliseconds=30000;
        CHECK(!gp_cancel(e,4));
        other.move=-9;
        std::atomic<bool> done{false};
        std::thread worker([&] {
            CHECK(gp_search(e,4,&o,&other)==GP_CANCELLED);
            done=true;
        });
        while (!gp_cancel(e,4)) {
            CHECK(!done && !gp_cancel(e,3));
            std::this_thread::yield();
        }
        worker.join();
        gp_state state;
        CHECK(other.move==-9 && !gp_cancel(e,4) && !gp_get_state(e,&state) &&
              state.plies==1 && state.turn==2);
        o.simulations=32;
        CHECK(!gp_search(e,5,&o,&r) && r.completed==32 && !gp_play(e,2,r.move));
        gp_destroy(e);

        // Two handles may search independently using the same request number.
        for (int ko:{GP_SIMPLE_KO,GP_POSITIONAL_SUPERKO}) {
            auto a=gp_create(1,n,ko,GP_ALLOW_SUICIDE);
            auto b=gp_create(1,n,ko,GP_ALLOW_SUICIDE);
            CHECK(a && b && !gp_handicap(a,3) && !gp_handicap(b,3));
            o.simulations=16;
            std::thread first([&] { CHECK(!gp_search(a,1,&o,&r)); });
            CHECK(!gp_search(b,1,&o,&other));
            first.join();
            CHECK(r.move==other.move && !gp_play(a,2,r.move));
            CHECK(!gp_get_state(b,&state) && !state.plies);
            gp_destroy(a);
            gp_destroy(b);
        }
    }
}
