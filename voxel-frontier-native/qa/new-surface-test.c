#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
int main(int argc,char **argv){
 assert(argc==3);
 char path[2048],msg[VF_TEXT]={0};FILE *f=fopen(argv[2],"r");assert(f);
 uint32_t seed,rng,after;double x,z,time,X,Y,Z,h,yaw;int kind,n=0,spawned=0;
 while(fscanf(f,"%"SCNu32" %"SCNu32" %"SCNu32" %lf %lf %lf %d %lf %lf %lf %lf %lf",&seed,&rng,&after,&x,&time,&z,&kind,&X,&Y,&Z,&h,&yaw)==12){
  snprintf(path,sizeof(path),"%s-%d",argv[1],n);
  assert(vf_open_parity_seed(path,seed,msg));
  p.x=x;p.y=50;p.z=z;p.time=time;parity_spawn_rng=rng;memset(mobs,0,sizeof(mobs));
  int got=modern_surface_spawn();Creature *m=mobs+3;
  if(got!=(kind!=0)||parity_spawn_rng!=after)fprintf(stderr,"Case %d: spawn %d/%d, rng %"PRIu32" / %"PRIu32"\n",n,got,kind,parity_spawn_rng,after);
  assert(got==(kind!=0)&&parity_spawn_rng==after);
  if(got){assert(m->kind==kind&&m->x==X&&fabs(m->y-Y)<1e-8&&m->z==Z&&m->hp==h&&fabs(m->yaw-yaw)<1e-12);spawned++;}
  assert(vf_close(msg));n++;
 }
 fclose(f);assert(n>=64&&spawned>=24);
 snprintf(path,sizeof(path),"%s-cap",argv[1]);assert(vf_open_parity_seed(path,184763,msg));
 memset(mobs,0,sizeof(mobs));
 for(int i=0;i<MOB_LIMIT;i++)mobs[i]=(Creature){.alive=1,.kind=i<3?TRADER_FARM:i>=MOB_LIMIT-4?D_GUARDIAN+i-(MOB_LIMIT-4):MOB_PIG,.hp=3,.x=p.x,.y=p.y,.z=p.z};
 VFState v;vf_state(&v);assert(v.actor_count==31);
 uint32_t before=parity_spawn_rng;assert(!modern_surface_spawn()&&parity_spawn_rng==before);
 mobs[6].alive=0;modern_compact();assert(!mobs[MOB_LIMIT-5].alive&&mobs[MOB_LIMIT-4].alive&&mobs[MOB_LIMIT-1].kind==16);
 assert(vf_close(msg));
 printf("Go/C surface spawn parity: %d one-player cases, %d accepted; capacity 24 surface + 4 Depths + 3 residents.\n",n,spawned);
}
