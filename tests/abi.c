#include "practice.h"
#include "check.h"
#include <math.h>
#include <string.h>
int main(void) {
    CHECK(gp_version()==1 && !gp_create(2,9,0,0) && !gp_create(1,7,0,0));
    CHECK(!gp_create(1,9,2,0) && !gp_create(1,9,1,-1));
    gp_engine *e=gp_create(1,9,1,0);
    uint8_t cells[81]={0}, owners[81];
    double margin;
    gp_state s;
    gp_result r;
    gp_options o;
    CHECK(e && gp_komi(e,NAN)==GP_INVALID && gp_komi(e,INFINITY)==GP_INVALID);
    CHECK(gp_board(e,cells,80)==GP_INVALID && gp_board(NULL,cells,81)==GP_INVALID);
    CHECK(gp_setup(e,NULL,81,1)==GP_INVALID && gp_setup(e,cells,80,1)==GP_INVALID);
    cells[80]=3;
    CHECK(gp_setup(e,cells,81,1)==GP_INVALID && gp_play(e,1,-2)==GP_INVALID);
    CHECK(gp_area(e,&margin,owners,80)==GP_INVALID && !gp_area(e,&margin,owners,81));
    CHECK(margin==-7.5 && owners[0]==0 && owners[80]==0);
    CHECK(gp_get_state(e,NULL)==GP_INVALID && gp_legal(NULL,1,1)==GP_INVALID);
    CHECK(gp_defaults(0,&o)==GP_INVALID && gp_defaults(6,&o)==GP_INVALID);
    CHECK(!gp_defaults(3,&o) && gp_search(e,0,&o,&r)==GP_INVALID);
    o.abi_version=2;
    CHECK(gp_search(e,1,&o,&r)==GP_INVALID);
    o.abi_version=1;
    o.arena_bytes++;
    CHECK(gp_search(e,2,&o,&r)==GP_INVALID);
    o.arena_bytes=0;
    CHECK(!gp_search(e,3,&o,&r) && r.stop==GP_ARENA && !r.nodes && r.move>=0);
    o.arena_bytes=100;
    CHECK(!gp_search(e,4,&o,&r) && r.stop==GP_ARENA && r.completed>0 &&
          r.arena_used<=r.arena_reserved && r.arena_reserved<=100);
    o.milliseconds=0;
    CHECK(!gp_search(e,5,&o,&r) && r.move>=0 && !r.completed && r.stop==GP_TIME);
    CHECK(!gp_get_state(e,&s) && !s.plies && s.turn==1 && !gp_play(e,s.turn,r.move));
    CHECK(!gp_board(e,cells,81) && cells[r.move]==1);
    CHECK(!gp_play(e,2,-1) && !gp_play(e,1,-1) && gp_search(e,6,&o,&r)==GP_FINISHED);
    memset(cells,0,sizeof cells);
    cells[0]=1;
    cells[1]=2;
    CHECK(!gp_setup(e,cells,81,1));
    CHECK(gp_dead_candidates(e,owners,80)==GP_INVALID);
    CHECK(!gp_dead_candidates(e,owners,81) && owners[0]==GP_LOW_CONFIDENCE && !owners[1]);
    CHECK(!gp_board(e,owners,81) && !memcmp(owners,cells,81));
    gp_destroy(e);
    gp_destroy(NULL);
    return 0;
}
