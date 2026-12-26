#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));
 idle_ticks=SOLO_AFK_TICKS;
 unsigned frame=modern_frame;double hp=p.hp,food=p.food,time=p.time,y=p.y;
 for(int i=0;i<240;i++)vf_tick(&(VFInput){0},1);
 assert(solo_afk()&&modern_frame-frame==240&&fabs(p.time-time-4)<1e-7&&p.hp==hp&&p.food==food&&p.y==y);
 vf_tick(&(VFInput){.active=1},1);assert(!solo_afk()&&modern_frame-frame==241);
 assert(vf_close(msg));
 puts("Modern AFK: global cadence advances, player position/hp/food protected, immediate wake.");
}
