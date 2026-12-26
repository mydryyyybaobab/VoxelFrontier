/* Fresh Go-world C residents: authority offer/trajectory fixtures and the
 * ordinary use/trade entry point, plus closed-door and threat behavior. */
#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static char message[VF_TEXT];

static void compare(FILE *in,const char *path){
 char record[4],bio[32],id[48],cost[48],reward[48];
 uint32_t seed;int x,y,z,sites=0,ticks=0,offer_rows=0,checked=0,roles[16]={0};
 while(fscanf(in,"%3s",record)==1){
  assert(!strcmp(record,"V")&&fscanf(in,"%"SCNu32" %d %d %d %31s",&seed,&x,&y,&z,bio)==5);
  remove(path);assert(vf_open_parity_seed(path,seed,message)&&world_gen==2);
  p.x=x+.5;p.y=y+1.01;p.z=z+2.5;
  memset(mobs,0,sizeof mobs);resident_clear();resident_modern_sync();next_spawn=1e10;
  assert(resident_site.valid&&resident_site.x==x&&resident_site.y==y&&resident_site.z==z);
  assert(!mobs[2].alive);
  for(int a=0;a<2;a++){
   int i,role,n;
   assert(fscanf(in,"%3s %d %d %d",record,&i,&role,&n)==4&&!strcmp(record,"O")&&i==a);
   roles[role]++;
   Creature *m=mobs+i;
   assert(m->alive&&m->hp==20&&m->kind==role&&m->x==x+(a?3:-3)+.5&&m->y==y+1.01&&m->z==z+.5);
   size_t count;const LocalOffer *offers=active_offers(&count);
   int c=0;
   for(size_t j=0;j<count;j++){
    const LocalOffer *o=offers+j;if(o->role!=role)continue;
    int a,b;
    assert(fscanf(in,"%3s %47s %47s %d %47s %d",record,id,cost,&a,reward,&b)==6&&!strcmp(record,"I"));
    assert(!strcmp(o->id,id)&&!strcmp(o->in,cost)&&!strcmp(o->give,reward)&&a==o->in_n&&b==o->give_n);
    c++;offer_rows++;
   }
   assert(c==n);
  }
  /* Re-arm the per-game RNG to compare the same simulation start: no other
   * actors, fields or mining actions are scheduled in these Go fixtures. */
  parity_spawn_rng=1234567;
  for(int tick=1;tick<=100;tick++){
   resident_tick(.05);ticks++;
   if(tick!=1&&tick%10!=0)continue;
   for(int a=0;a<2;a++){
    int t,i;double x,y,z,yaw;
    assert(fscanf(in,"%3s %d %d %lf %lf %lf %lf",record,&t,&i,&x,&y,&z,&yaw)==7&&!strcmp(record,"W")&&t==tick&&i==a);
    Creature *m=mobs+i;
    if(fabs(m->x-x)>1e-8||fabs(m->y-y)>1e-8||fabs(m->z-z)>1e-8||fabs(m->yaw-yaw)>1e-8){
     fprintf(stderr,"Go mismatch seed %"PRIu32", %s center %d,%d tick %d resident %d: pos %.12g,%.12g,%.12g/%.12g,%.12g,%.12g yaw %.12g/%.12g\n",
      seed,bio,resident_site.x,resident_site.z,tick,i,m->x,m->y,m->z,x,y,z,m->yaw,yaw);
     exit(1);
    }
    checked++;
   }
  }
  assert(vf_close(message));sites++;
 }
 assert(sites>=14&&roles[TRADER_FARM]>0&&roles[TRADER_MASON]>0&&roles[TRADER_FISH]>0&&roles[TRADER_WOOD]>0);
 printf("Go/C residents: %d villages, %d matching offers, %d authoritative ticks, %d exact trajectory samples.\n",sites,offer_rows,ticks,checked);
}

static void use_trade(void){
 Creature *m=mobs;
 int found=0;
 for(int dz=-3;dz<=3&&!found;dz++)for(int dx=-3;dx<=3&&!found;dx++){
  int x=(int)floor(m->x)+dx,z=(int)floor(m->z)+dz;
  if(hypot(dx,dz)<1||hypot(dx,dz)>2.6||!resident_walkable(x,z))continue;
  p.x=x+.5;p.z=z+.5;p.y=m->y;p.eye=1.62;
  double a=m->x-p.x,b=m->z-p.z;
  last.yaw=(float)atan2(a,b);last.pitch=(float)atan2(1.2-p.eye,hypot(a,b));
  if(aim_creature(4.5)==0)found=1;
 }
 assert(found&&vf_action(VA_USE,NULL,0,0,message)&&p.station==VS_TRADE&&trade_actor==0);
 VFState view={0};ecosystem_snapshot(&view);
 assert(view.profession==TRADER_FARM&&view.offer_count==4&&!strcmp(view.offers[0].id,"wheat_emerald"));
 assert(store(p.bag,"wheat",3)&&vf_action(VA_TRADE,"wheat_emerald",0,0,message));
 assert(!consume(p.bag,"wheat",1)&&consume(p.bag,"emerald",1));
 double ox=m->x,oz=m->z;
 for(int i=0;i<120;i++)vf_tick(&(VFInput){.active=1,.yaw=last.yaw,.pitch=last.pitch},1);
 assert(p.station==VS_TRADE&&m->x==ox&&m->z==oz);
 assert(vf_action(VA_CLOSE,NULL,0,0,message));
}

static void behavior(const char *path){
 remove(path);assert(vf_open_parity_seed(path,42,message)&&world_gen==2);
 Place village=nearest_site((int)p.x,(int)p.z,GEOVILLAGE);assert(village.valid);
 p.x=village.x+.5;p.y=village.y+1.01;p.z=village.z+2.5;
 next_spawn=1e10;resident_modern_sync();
 assert(resident_site.valid&&!mobs[2].alive);
 use_trade();
 /* Start from a real furnished site and its unmodified generated doors. */
 p.x=village.x+.5;p.y=village.y+1.01;p.z=village.z+2.5;
 resident_modern_spawn(village,0);resident_modern_spawn(village,1);
 mobs[4]=(Creature){.x=village.x+.5,.y=village.y+1.01,.z=village.z+.5,.hp=18,.kind=MOB_ZOMBIE,.alive=1};
 for(int i=0;i<400;i++)resident_tick(.05);
 ResidentWalk *w=resident_walk;
 assert(w->inside&&w->panic>0&&w->door>=0&&!resident_line(mobs,mobs+4));
 int x=resident_x(w->door),z=resident_z(w->door),y=village.y+1,b=block(x,y,z);
 assert((b==DOOR_X||b==DOOR_Z)&&block(x,y+1,z)==b+4);
 mobs[4].hp=0;
 for(int i=0;i<180;i++)resident_tick(.05);
 assert(!w->inside&&!w->leaving&&!w->panic&&block(x,y,z)==b&&block(x,y+1,z)==b+4);
 /* Leaving the activation radius clears this transient walker immediately. */
 p.x=village.x+52.;p.z=village.z;resident_modern_sync();
 assert(!resident_site.valid&&!mobs[0].alive&&!mobs[1].alive);
 p.x=village.x+.5;p.z=village.z+2.5;resident_modern_sync();
 assert(mobs[0].alive&&mobs[0].x==village.x-2.5);
 assert(vf_close(message)&&vf_open_parity_seed(path,17,message)&&world_gen==2&&p.seed==42);
 assert(mobs[0].alive&&mobs[0].x==village.x-2.5);

 /* Reproduce the Go village_ai_test.go ray fixture on an isolated platform. */
 for(x=4;x<=11;x++)for(z=2;z<=7;z++){
  assert(put(x,1,z,STONE)&&put(x,2,z,AIR)&&put(x,3,z,AIR)&&put(x,4,z,AIR));
 }
 p.x=10.5;p.y=2.01;p.z=3.5;idle_ticks=0;
 memset(mobs,0,sizeof mobs);resident_clear();
 mobs[0]=(Creature){.x=5.5,.y=2.01,.z=6.5,.hp=20,.kind=TRADER_FARM,.alive=1};
 Creature *m=mobs+4;*m=(Creature){.x=5.5,.y=2.01,.z=3.5,.hp=18,.kind=MOB_ZOMBIE,.alive=1};
 double d;
 assert(modern_zombie_target(m,&d)==0&&d==3);
 assert(put(5,2,5,DOOR_X)&&put(5,3,5,DOOR_X+4));
 assert(modern_zombie_target(m,&d)==-2&&d==5);
 assert(put(5,2,5,DOOR_OPEN_X)&&put(5,3,5,DOOR_OPEN_X+4));
 assert(modern_zombie_target(m,&d)==0&&d==3);
 m->z=5.65;m->x=5.5;m->ground=1;mobs[0].hp=3;
 modern_animal_step(m,.05);
 assert(mobs[0].hp==0&&resident_walk[0].rest==30);
 assert(vf_close(message));
 puts("Fresh Go-world C: normal Use and trade, plan-based paired-door refuge and release, transient reload, and nearest/zombie ray/rest behavior.");
}

int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f);
 compare(f,argv[2]);fclose(f);behavior(argv[2]);return 0;
}
