#include "../Practice/core.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {
using std::string;
constexpr char commands[] =
    "protocol_version\nname\nversion\nknown_command\nlist_commands\nquit\n"
    "boardsize\nclear_board\nkomi\nplay\ngenmove\nundo\nshowboard\nfixed_handicap\n"
    "final_score\ngp-level\ngp-budget\ngp-seed\ngp-rules";
constexpr char letters[] = "ABCDEFGHJKLMNOPQRST";
bool known(const string &name) {
    return ("\n"+string(commands)+"\n").find("\n"+name+"\n") != string::npos;
}
template<class T> bool number(const string &token, T &out) {
    auto end = token.data()+token.size();
    auto r = std::from_chars(token.data(),end,out);
    return r.ec == std::errc{} && r.ptr == end;
}
string lower(string s) {
    for (auto &ch:s) if (ch>='A' && ch<='Z') ch += 'a'-'A';
    return s;
}
string vertex(int p,int n) {
    if (p==GP_PASS) return "pass";
    return string(1,letters[p%n])+std::to_string(p/n+1);
}
int point(string s,int n) {
    s=lower(s);
    if (s=="pass") return GP_PASS;
    if (s.size()<2 || s.size()>3) return -2;
    int y;
    auto x=lower(letters).find(s[0]);
    if (x>=size_t(n) || !number(s.substr(1),y) || y<1 || y>n) return -2;
    return int(x)+n*(y-1);
}
struct Reply { bool ok; string body; };
const Reply syntax{false,"syntax error"}, done{true,""};

struct Session {
    gp_engine e{19,true,false};
    practice::Game &g=e.game;
    gp_options options{};
    uint64_t id=0;
    Session() { gp_defaults(3,&options); }
    void reset(int n,bool ps,bool suicide) {
        double k=g.komi;
        g=practice::Game(n,ps,suicide);
        g.komi=k;
    }
    Reply run(const string &cmd,const std::vector<string> &args) {
        if (!known(cmd)) return {false,"unknown command"};
        size_t need=0;
        if (cmd=="play" || cmd=="gp-budget" || cmd=="gp-rules") need=2;
        if (cmd=="known_command" || cmd=="komi" || cmd=="boardsize" || cmd=="genmove" ||
            cmd=="fixed_handicap" || cmd=="gp-level" || cmd=="gp-seed") need=1;
        if (args.size()!=need) return syntax;
        if (cmd=="protocol_version") return {true,"2"};
        if (cmd=="name") return {true,"Go Practice"};
        if (cmd=="version") return {true,"0.2.0-rc.1"};
        if (cmd=="known_command") return {true,known(args[0])?"true":"false"};
        if (cmd=="list_commands") return {true,commands};
        if (cmd=="quit") return done;
        if (cmd=="clear_board" || cmd=="boardsize") {
            int n=g.n;
            if (need && !number(args[0],n)) return syntax;
            if (n!=9 && n!=13 && n!=19) return {false,"unacceptable size"};
            reset(n,g.superko,g.suicide);
        } else if (cmd=="komi") {
            std::istringstream in(args[0]);
            double k;
            if (!(in>>k) || !in.eof() || gp_komi(&e,k)) return syntax;
        } else if (cmd=="fixed_handicap") {
            int k;
            if (!number(args[0],k)) return syntax;
            if (g.ply() || g.now().board!=practice::Cells{}) return {false,"board not empty"};
            if (gp_handicap(&e,k)) return {false,"invalid number of stones"};
            string list;
            for (int p=0;p<g.area;++p)
                if (g.now().board[p]) list+=(list.empty()?"":" ")+vertex(p,g.n);
            return {true,list};
        } else if (cmd=="gp-rules") {
            if ((args[0]!="simple" && args[0]!="positional") ||
                (args[1]!="allow" && args[1]!="forbid")) return syntax;
            if (g.ply() || g.now().board!=practice::Cells{}) return {false,"board not empty"};
            reset(g.n,args[0]=="positional",args[1]=="allow");
        } else if (cmd=="gp-level") {
            uint32_t level;
            auto seed=options.seed;
            if (!number(args[0],level) || gp_defaults(level,&options)) return syntax;
            options.seed=seed;
        } else if (cmd=="gp-budget") {
            uint32_t ms,sims;
            if (!number(args[0],ms) || !number(args[1],sims) || ms>60000 || sims>10000000)
                return syntax;
            options.milliseconds=ms;
            options.simulations=sims;
        } else if (cmd=="gp-seed") {
            uint64_t seed;
            if (!number(args[0],seed)) return syntax;
            options.seed=seed;
        } else if (cmd=="undo") {
            if (gp_undo(&e)) return {false,"cannot undo"};
        } else if (cmd=="play" || cmd=="genmove") {
            string color=lower(args[0]);
            int c=color=="b" || color=="black" ? 1 : color=="w" || color=="white" ? 2 : 0;
            if (!c) return syntax;
            if (cmd=="play") {
                int p=point(args[1],g.n);
                if (p < GP_PASS) return syntax;
                int rc=g.play(c,p,true,false);
                if (rc==GP_FINISHED) return {false,"game finished"};
                if (rc==GP_LIMIT) return {false,"history limit"};
                if (rc) return {false,"illegal move"};
            } else {
                gp_result r;
                if (practice::query(e,c,++id,options,r) || g.play(c,r.move,true,false))
                    return {false,"cannot generate move"};
                return {true,vertex(r.move,g.n)};
            }
        } else if (cmd=="showboard") {
            std::ostringstream out;
            out<<"\n   ";
            for (int x=0;x<g.n;++x) out<<letters[x]<<' ';
            for (int y=g.n-1;y>=0;--y) {
                out<<'\n'<<std::setw(2)<<y+1;
                for (int x=0;x<g.n;++x) out<<' '<<".XO"[g.now().board[x+y*g.n]];
            }
            return {true,out.str()};
        } else if (cmd=="final_score") {
            if (g.now().passes!=2) return {false,"cannot score"};
            double score=g.score();
            if (!score) return {true,"0"};
            std::ostringstream out;
            out<<(score>0?"B+":"W+")<<std::setprecision(12)<<std::abs(score);
            return {true,out.str()};
        }
        return done;
    }
};
}

int main() {
    Session session;
    string line;
    while (std::getline(std::cin,line)) {
        line.resize(std::min(line.size(),line.find('#')));
        line.erase(std::remove_if(line.begin(),line.end(),
            [](unsigned char ch){return (ch<32 && ch!='\t') || ch==127;}),line.end());
        std::istringstream in(line);
        string cmd,id,arg;
        if (!(in>>cmd)) continue;
        if (cmd.find_first_not_of("0123456789")==string::npos) {
            id=cmd;
            cmd.clear();
            in>>cmd;
        }
        std::vector<string> args;
        while (in>>arg) args.push_back(arg);
        auto reply=session.run(cmd,args);
        std::cout<<(reply.ok?'=':'?')<<id<<' '<<reply.body<<"\n\n"<<std::flush;
        if (cmd=="quit" && reply.ok) break;
    }
}
