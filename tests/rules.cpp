#include "practice.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <random>
#include <set>
#include <string>
#include <vector>

using Board = std::array<uint8_t,361>;
static Board board(gp_engine *e) {
    Board b{};
    CHECK(!gp_board(e,b.data(),b.size()));
    return b;
}
static void reject(gp_engine *e,int color,int point,int expected) {
    gp_state a,b;
    auto old=board(e);
    CHECK(!gp_get_state(e,&a));
    CHECK(gp_legal(e,color,point)==expected && gp_play(e,color,point)==expected);
    CHECK(!gp_get_state(e,&b) && a.turn==b.turn && a.plies==b.plies &&
          a.passes==b.passes && a.komi==b.komi && old==board(e));
}
static void ko(Board &b, int n, int x, int victim) {
    int q = n+x, p = q+n;
    b[q] = b[p-1] = b[p+1] = b[p+n] = victim;
    b[q-1] = b[q+1] = b[q-n] = 3-victim;
}
static void cases(int n, int ps) {
    auto e = gp_create(1,n,ps,0);
    CHECK(e && gp_undo(e)==GP_NO_UNDO);
    for (int c:{-1,0,3}) reject(e,c,0,GP_INVALID);
    reject(e,2,0,GP_TURN);
    CHECK(!gp_komi(e,6.5) && !gp_play(e,1,0));
    reject(e,2,0,GP_OCCUPIED);
    CHECK(gp_play(e,2,0)==GP_OCCUPIED && gp_play(e,2,n*n)==GP_INVALID);
    CHECK(!gp_play(e,2,-1) && !gp_play(e,1,-1));
    reject(e,2,1,GP_FINISHED);
    reject(e,2,-1,GP_FINISHED);
    reject(e,1,1,GP_TURN);
    gp_state s;
    CHECK(!gp_undo(e) && !gp_get_state(e,&s) && s.passes==1 && s.komi==6.5);
    CHECK(!gp_play(e,1,1));
    CHECK(!gp_get_state(e,&s) && s.passes==0 && s.turn==2 && s.plies==3);
    Board b{};
    for (int k=2;k<=9;k++) {
        CHECK(!gp_setup(e,b.data(),b.size(),1) && !gp_handicap(e,k));
        auto h = board(e);
        int low=n==9?2:3, high=n-1-low, m=n/2;
        Board want{};
        want[low+n*low]=want[high+n*high]=1;
        if (k>=3) want[low+n*high]=1;
        if (k>=4) want[high+n*low]=1;
        if (k>=6) want[low+n*m]=want[high+n*m]=1;
        if (k>=8) want[m+n*low]=want[m+n*high]=1;
        if (k>=5 && k%2) want[m+n*m]=1;
        CHECK(h==want && !gp_legal(e,2,0));
        CHECK(gp_undo(e)==GP_NO_UNDO && gp_handicap(e,3)==GP_INVALID);
    }
    b[1]=b[n]=2;
    CHECK(!gp_setup(e,b.data(),b.size(),1) && gp_play(e,1,0)==GP_SUICIDE);
    reject(e,1,0,GP_SUICIDE);
    b[0]=1;
    CHECK(gp_setup(e,b.data(),b.size(),1)==GP_INVALID && !board(e)[0]);
    b[0]=0;
    b[2]=b[n+1]=b[2*n]=1;
    CHECK(!gp_setup(e,b.data(),b.size(),1) && !gp_play(e,1,0));
    auto captured = board(e);
    CHECK(captured[0]==1 && !captured[1] && !captured[n]);
    CHECK(!gp_undo(e) && board(e)==b && !gp_play(e,1,0) && board(e)==captured);
    double margin;
    CHECK(!gp_komi(e,6.5) && !gp_area(e,&margin,nullptr,0) && margin==n*n-6.5);
    b = {};
    ko(b,n,1,2); ko(b,n,4,1); ko(b,n,7,2);
    CHECK(!gp_setup(e,b.data(),b.size(),1) && !gp_play(e,1,2*n+1));
    reject(e,2,n+1,GP_REPEAT);
    CHECK(!gp_undo(e));
    for (int i=0;i<6;i++) {
        int p=(i<3?2*n:n)+1+3*(i%3);
        CHECK(gp_play(e,1+i%2,p)==(ps && i==5?GP_REPEAT:GP_OK));
    }
    CHECK((board(e)==b)==!ps);
    if (!ps && n==9) {
        // With simple ko, triple ko permits a legal history all the way to the cap.
        for (int i=6;i<GP_MAX_PLIES;i++) {
            int p=(i%6<3?2*n:n)+1+3*(i%3);
            CHECK(!gp_play(e,1+i%2,p));
        }
        reject(e,1,3*n+3,GP_LIMIT);
        gp_options o;
        gp_result r;
        CHECK(!gp_defaults(3,&o));
        for (int c:{1,2}) {
            CHECK(!gp_search(e,c,&o,&r) && r.stop==GP_CAP_PASS && r.move==-1 && !r.completed);
            CHECK(!gp_play(e,c,r.move));
        }
        CHECK(!gp_get_state(e,&s) && s.passes==2 && s.plies==GP_MAX_PLIES+2);
        CHECK(gp_search(e,3,&o,&r)==GP_FINISHED);
        CHECK(!gp_area(e,&margin,nullptr,0) && !gp_undo(e) && !gp_undo(e) && !gp_undo(e));
        CHECK(!gp_play(e,2,-1) && !gp_play(e,1,-1));
        CHECK(!gp_get_state(e,&s) && s.passes==2 && s.plies==GP_MAX_PLIES+1);
        CHECK(!gp_setup(e,b.data(),b.size(),1) && !gp_play(e,1,2*n+1));
    }
    gp_destroy(e);
    e=gp_create(1,n,ps,1);
    b={}; b[1]=b[n]=2;
    CHECK(!gp_setup(e,b.data(),b.size(),1));
    CHECK(gp_play(e,1,0)==(ps?GP_REPEAT:GP_OK) && board(e)==b);
    b[0]=1; b[1]=0; b[2]=b[n+1]=2;
    CHECK(!gp_setup(e,b.data(),b.size(),1) && !gp_play(e,1,1));
    CHECK(!board(e)[0] && !board(e)[1]);
    gp_destroy(e);
}

// Independent oracle: text boards, set closure, and direct history comparisons.
struct Oracle {
    int n;
    bool ps, suicide;
    std::vector<std::string> states;
    std::set<int> neighbors(int p) const {
        std::set<int> z;
        if (p%n) z.insert(p-1);
        if (p%n<n-1) z.insert(p+1);
        if (p>=n) z.insert(p-n);
        if (p<n*n-n) z.insert(p+n);
        return z;
    }
    bool remove(std::string &b,int p) const {
        std::set<int> pending{p}, group;
        while (!pending.empty()) {
            int q=*pending.begin();
            pending.erase(q);
            group.insert(q);
            for (int r:neighbors(q)) {
                if (!b[r]) return false;
                if (b[r]==b[p] && !group.count(r)) pending.insert(r);
            }
        }
        for (int q:group) b[q]=0;
        return true;
    }
    int trial(int c,int p,std::string &b) const {
        b=states.back();
        if (p<0) return GP_OK;
        if (b[p]) return GP_OCCUPIED;
        b[p]=char(c);
        for (int q:neighbors(p)) if (b[q]==3-c) remove(b,q);
        if (remove(b,p) && !suicide) return GP_SUICIDE;
        if (ps ? std::find(states.begin(),states.end(),b)!=states.end()
               : states.size()>1 && states[states.size()-2]==b) return GP_REPEAT;
        return GP_OK;
    }
};

static void differential(int n,bool ps,bool suicide) {
    auto e=gp_create(1,n,ps,suicide);
    Oracle o{n,ps,suicide,{std::string(n*n,0)}};
    std::mt19937 rng(307+n+ps*100+suicide*200);
    std::vector<int> moves;
    for (int i=0;i<2*n*n;i++) {
        if (i%13==10) {
            CHECK(!gp_undo(e));
            o.states.pop_back();
            moves.pop_back();
        }
        int c=1+moves.size()%2;
        std::vector<int> legal;
        std::string b;
        for (int p=-1;p<n*n;p++) {
            int r=o.trial(c,p,b);
            CHECK(gp_legal(e,c,p)==r);
            if (!r && p>=0) legal.push_back(p);
        }
        int p=legal.empty() || i%47==20 ? -1 : legal[rng()%legal.size()];
        if (p<0 && !moves.empty() && moves.back()<0) break;
        CHECK(!o.trial(c,p,b) && !gp_play(e,c,p));
        o.states.push_back(b);
        moves.push_back(p);
        CHECK(std::equal(b.begin(),b.end(),board(e).begin()));
    }
    auto replay=gp_create(1,n,ps,suicide);
    int c=1;
    for (int p:moves) { CHECK(!gp_play(replay,c,p)); c=3-c; }
    CHECK(board(e)==board(replay));
    // Complete the oracle's random prefix with passes and check the boundary.
    int remaining=(!moves.empty() && moves.back()==GP_PASS) ? 1 : 2;
    for (int j=0;j<remaining;j++) {
        CHECK(!gp_play(e,c,GP_PASS));
        c=3-c;
    }
    for (int p=GP_PASS;p<n*n;p++) CHECK(gp_legal(e,c,p)==GP_FINISHED);
    CHECK(board(e)==board(replay));
    CHECK(!gp_undo(e) && !gp_legal(e,3-c,GP_PASS));
    gp_destroy(replay);
    gp_destroy(e);
}
int main() {
    for (int n:{9,13,19}) for (bool ps:{false,true}) {
        cases(n,ps);
        for (bool suicide:{false,true}) differential(n,ps,suicide);
    }
}
