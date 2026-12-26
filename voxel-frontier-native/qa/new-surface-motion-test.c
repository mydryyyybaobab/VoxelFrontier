#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
int main(int argc,char **argv){
 assert(argc==3);char msg[VF_TEXT]={0};assert(vf_open_parity_seed(argv[1],184763,msg));
 FILE *f=fopen(argv[2],"r");assert(f);
 for(int z=-12;z<=12;z++)for(int x=-10;x<=22;x++){
  assert(put(x,43,z,STONE));for(int y=44;y<=50;y++)assert(put(x,y,z,AIR));
 }
 for(int s=0;s<4;s++){
  memset(mobs,0,sizeof(mobs));parity_spawn_rng=1234567;
  Creature *m=mobs+3;
  *m=(Creature){.kind=s==0?MOB_PIG:s==1?MOB_SHEEP:MOB_ZOMBIE,.x=s==3?13.5:4.5,.y=44.01,.z=.5,.yaw=1.25,.hp=18,.alive=1,.ground=1,.turn=.7};
  if(s==1){m->aggro=8;m->vy=3.2;m->knock_x=4.8;}
  if(s==3){m->aggro=4;m->last_x=4;m->last_y=44.01;m->last_z=.5;}
  for(int i=0;i<80;i++){
   p.x=.5;p.y=44.01;p.z=.5;p.hp=20;p.eye=1.62;p.time+=.05;player_hit_at=p.time+10;
   modern_animal_step(m,.05);
   int k,j;double x,y,z,vy,yaw,aggro,turn;char flag[8];uint32_t rng;
   assert(fscanf(f,"%d %d %lf %lf %lf %lf %lf %lf %lf %7s %"SCNu32,&k,&j,&x,&y,&z,&vy,&yaw,&aggro,&turn,flag,&rng)==11&&k==s&&j==i);
   if(fabs(m->x-x)+fabs(m->y-y)+fabs(m->z-z)+fabs(m->vy-vy)+fabs(m->yaw-yaw)>1e-7){
    fprintf(stderr,"Scenario %d step %d C x/y/z %.8f %.8f %.8f vel %.8f yaw %.8f ; Go %.8f %.8f %.8f vel %.8f yaw %.8f\n",
     s,i,m->x,m->y,m->z,m->vy,m->yaw,x,y,z,vy,yaw);
    return 1;
   }
   assert(m->ground==!strcmp(flag,"true")&&fabs(m->aggro-aggro)<1e-8&&fabs(m->turn-turn)<1e-8&&parity_spawn_rng==rng);
  }
 }
 fclose(f);assert(vf_close(msg));puts("Go/C surface physics replay: 320 ticks, roaming/fleeing/chasing/knockback.");
}
