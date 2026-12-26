#include "../solo.c"
#include "../combat-native.inc"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};assert(vf_open_parity_seed(argv[1],184763,msg));
 LDWorld w=parity_depth_world();NDVec a;double yaw;assert(nd_spawn_candidate(w,1,0,&a,&yaw));
 int x=(int)floor(a.x),z=(int)floor(a.z);
 for(int i=x-3;i<=x+6;i++)for(int j=z-3;j<=z+3;j++){
  if(!nd_fixed(w,(BTPos){i,29,j}))assert(put(i,29,j,STONE));
  for(int y=30;y<=34;y++)if(!nd_fixed(w,(BTPos){i,y,j}))assert(put(i,y,j,AIR));
 }
 p.x=a.x+4.;p.y=a.y;p.z=a.z;p.eye=1.62;p.hp=20;
 nd_progress=(NDProgress){.visited=1};nd_rest[0]=nd_rest[2]=nd_rest[3]=100;
 Creature *archer=mobs+MOB_LIMIT-3;
 *archer=(Creature){.x=a.x,.y=a.y,.z=a.z,.hp=14,.kind=14,.alive=1};
 nd_ai[1]=(NDMob){.motion={.ground=1}};
 VFState s;VFCombatFeedback feedback={0};vf_state(&s);vf_combat_feed(&feedback,&s,1);
 p.time+=.05;nd_combat_step(.05);vf_state(&s);
 int seen=0;for(int i=0;i<s.actor_count;i++)if(s.actors[i].cue==VF_CUE_ARROW){
  assert(s.actors[i].has_target&&fabs(s.actors[i].target_x-p.x)<.0003);
  seen++;
 }
 assert(seen==1&&!p.hit_seq&&nd_shot_count==0);
 for(int i=0;i<10;i++){p.time+=.05;nd_combat_step(.05);}
 assert(nd_ai[1].cue==ND_ARROW&&nd_shot_count==0&&!p.hit_seq);
 for(int i=0;i<30&&!p.hit_seq;i++){p.time+=.05;nd_combat_step(.05);}
 assert(p.hit_seq==1&&p.hit_damage==2&&p.hp==18);
 vf_state(&s);vf_combat_feed(&feedback,&s,5);assert(feedback.hit_until==5+.65);
 vf_combat_feed(&feedback,&s,5.4);assert(feedback.hit_until==5+.65);
 solo_damage_event(-1);assert(p.hit_seq==1);
 nd_grace=p.time+5;nd_damage(3);assert(p.hit_seq==1);
 nd_grace=0;player_hit_at=0;idle_ticks=SOLO_AFK_TICKS;nd_damage(3);assert(p.hit_seq==1);
 idle_ticks=0;
 archer->alive=1;archer->hp=14;mob_target=MOB_LIMIT-3;player_attack_at=0;grounded=0;vy=-1;
 assert(mob_strike()&&p.strike_seq==1&&p.strike_damage==1.5&&p.critical);
 vf_state(&s);vf_combat_feed(&feedback,&s,6);assert(feedback.strike_until==6+.65&&feedback.critical);
 vf_combat_feed(&feedback,&(VFState){0},6.1);vf_combat_feed(&feedback,&s,6.2);
 assert(feedback.strike_until==6+.65&&feedback.hit_until==5+.65);
 assert(vf_close(msg));puts("Combat: real archer windup before shot/hit, crit, Grace, AFK and duplicate snapshot suppression.");
}
