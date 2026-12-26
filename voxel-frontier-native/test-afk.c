#include "solo.c"
#include <assert.h>

static void sim(VFInput in,unsigned n){
 for(unsigned i=0;i<n;i++)vf_tick(&in,1);
}
int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT]={0};
 assert(vf_open(argv[1],msg));
 for(int x=-2;x<=2;x++)for(int z=-2;z<=2;z++){
  assert(put(x,43,z,STONE));
  for(int y=44;y<=52;y++)assert(put(x,y,z,AIR));
 }
 p.x=p.z=.5;p.y=44.001;grounded=1;next_spawn=1e8;
 p.food=0;starve=0;
 sim((VFInput){0},SOLO_AFK_TICKS-1);
 VFState s;
 vf_state(&s);assert(!s.afk&&s.hp==19);
 assert(put(0,45,0,WATER));assert(put(0,44,0,WATER));
 double pos=p.y,t=p.time,left=starve;
 airless=12.9;bandage_at=t+1.5;
 VFStack drop={.id="cobble",.count=3};
 assert(add_drop(drop,p.x,p.y+.2,p.z,0));
 mobs[4]=(Creature){.x=p.x,.y=p.y,.z=p.z+1,.kind=MOB_ZOMBIE,.alive=1,.hp=20,.turn=t+500};
 sim((VFInput){0},60*35);
 vf_state(&s);
 assert(s.afk&&s.hp==19&&s.food==0&&starve==left&&airless==12.9);
 assert(s.y==pos&&s.time>t+34&&fabs(bandage_at-s.time-1.5)<1e-8);
 assert(drop_count==1&&drops[0].y==pos+.2&&mobs[4].z==1.5);
 // A slot change wakes us even without a movement/physics step.
 vf_tick(&(VFInput){.slot=2},0);vf_state(&s);assert(!s.afk);
 // Actual input resumes after the frozen clock, rather than causing catch-up.
 sim((VFInput){.slot=2},1);assert(starve>left&&starve<left+.02);
 assert(drop_count==0);
 // Held crouch keeps the player active, matching Go readControls.
 idle_ticks=SOLO_AFK_TICKS-3;
 sim((VFInput){.slot=2,.crouch=1},8);vf_state(&s);assert(!s.afk);
 idle_ticks=SOLO_AFK_TICKS;assert(vf_action(VA_CLOSE,NULL,0,0,msg));
 vf_state(&s);assert(!s.afk);
 idle_ticks=SOLO_AFK_TICKS;assert(vf_close(msg)&&vf_open(argv[1],msg));
 vf_state(&s);assert(!s.afk);
 assert(vf_close(msg));
 puts("OK: 30-second AFK, protected player/loot/clocks, activity resumes, transient on reload.");
}
