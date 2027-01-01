#include "practice.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using Board=std::array<uint8_t,361>;
static int cases=0;
static void probe(const char *label,int n,Board b,int c,const std::vector<int> &expected) {
    auto e=gp_create(1,n,1,0);
    CHECK(e && !gp_setup(e,b.data(),b.size(),c));
    int hits=0;
    for (int level=1;level<=5;level++) {
        gp_options o;
        gp_defaults(level,&o);
        o.simulations=64;
        o.milliseconds=30000;
        o.seed=173*level;
        gp_result r;
        CHECK(!gp_search(e,level,&o,&r) && !gp_legal(e,c,r.move));
        if (std::find(expected.begin(),expected.end(),r.move)!=expected.end()) ++hits;
        else std::cerr<<label<<" miss level="<<level<<" move="<<r.move<<"\n";
    }
    std::cout<<label<<" "<<hits<<"/5"<<std::endl;
    CHECK(hits==5);
    ++cases;
    gp_destroy(e);
}
static Board fixture(std::string black,std::string white) {
    Board b{};
    for (int c:{1,2}) {
        auto &s=c==1?black:white;
        for (size_t j=0;j<s.size();j+=2) {
            int p=s[j]-'a'+9*(s[j+1]-'1');
            CHECK(p>=0 && p<81 && !b[p]);
            b[p]=c;
        }
    }
    return b;
}
int main() {
    for (int n:{9,13,19}) {
        std::vector<int> corners,remaining;
        Board b{};
        int line=n==9?2:3;
        b[line+n*line]=1;
        for (int p=0;p<n*n;++p) {
            int x=p%n,y=p/n;
            int a=std::min(x,n-1-x),d=std::min(y,n-1-y);
            if (std::min(a,d)<line-1 || std::max(a,d)>line+2) continue;
            corners.push_back(p);
            if (x>n/2 || y>n/2) remaining.push_back(p);
        }
        probe("empty",n,{},1,corners);
        probe("open corner",n,b,2,remaining);
    }
    // Letters here are consecutive a..i, bottom row first.
    probe("corner capture",9,fixture("b1","a1"),1,{9});
    probe("side capture",9,fixture("b1d1","c1"),1,{11});
    probe("center capture",9,fixture("c4d3e4","d4"),1,{39});
    probe("chain capture",9,fixture("b3b4c2d3d4","c3c4"),1,{38});
    probe("two captures",9,fixture("b2a3c1","a2b1"),1,{0});
    probe("capture inside",9,fixture("a2b1","a3b2c1"),2,{0});
    probe("capture choice",9,fixture("a2h9","a1i9"),1,{1,71});
    probe("snap ko",9,fixture("b1a2c2","b2a3c3b4"),1,{19});
    probe("corner rescue",9,fixture("b1","a1"),2,{9});
    probe("wall rescue",9,fixture("d3d4","c3c4d2e3e4"),1,{39});
    probe("side rescue",9,fixture("f1","e1g1"),1,{14});
    probe("rescue choice",9,fixture("b1h9","a1i9"),2,{9,71});
    probe("connect",9,fixture("a1c1","a2d1"),1,{1});
    std::vector<int> safe;
    for (int p=0;p<81;++p) if (p!=0 && p!=40) safe.push_back(p);
    probe("corner eye",9,fixture("a2b1b2","h8"),1,safe);
    probe("center eye",9,fixture("d5f5e4e6d4d6f4f6","b2"),1,safe);
    probe("self atari",9,fixture("g6","a2"),1,safe);
    Board split{};
    for (int p=0;p<81;++p) split[p]=p%9<4?1:2;
    for (int p:{10,64,16,70}) split[p]=0;
    probe("settled",9,split,1,{-1});
    split[40]=0;
    probe("last shared liberty",9,split,2,{40});
    split[30]=0;
    probe("two neutral points",9,split,1,{30,40});
    Board lead{};
    lead.fill(1);
    lead[0]=lead[2]=lead[72]=lead[80]=0;
    probe("large lead",9,lead,1,{-1});
    probe("large deficit",9,lead,2,{-1});
    CHECK(cases==27);
}
