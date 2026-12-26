#include "../new-depths-runtime.inc"
#include <assert.h>
#include <stdio.h>
static NDVec mock_spawn(void *ctx){(void)ctx;return (NDVec){.5,50,.5};}
static int mock_box(void *ctx,NDVec p,double r,double h){(void)ctx;(void)r;(void)h;return p.x<2048&&p.y<20;}
static int mock_wet(void *ctx,NDVec p){(void)ctx;return p.x>9&&p.x<11;}
typedef struct {int seals,rewards,room;} Bag;
static int mock_bag(void *ctx,const char *const *ids,int n,int adding){
 Bag *b=ctx;
 if(adding){assert(n==1&&!strcmp(ids[0],"depths_blade"));if(!b->room)return 0;b->rewards++;return 1;}
 assert(n==3&&!strcmp(ids[2],"basalt_seal"));if(b->seals!=3)return 0;b->seals=0;return 1;
}
int main(void){
 for(unsigned seed=0;seed<100;seed++){
  Bag bag={0};NDEnv e={{seed,0},&bag,mock_box,mock_wet,mock_bag,mock_spawn};
  NDProgress d={0};NDVec p={1.5,20.01,1.5};double yaw=.75;
  assert(nd_gate_use(&e,&d,(BTPos){1,20,1},&p,&yaw)==ND_ARRIVED&&d.visited&&d.has_back);
  assert(p.x==4112.5&&p.y==30.01&&p.z==.5);
  assert(!nd_discover(e.world,&d,p)&&nd_gate_use(&e,&d,(BTPos){4119,30,0},&p,&yaw)==ND_FAIL);
  p=nd_center(nd_checkpoint(e.world));assert(nd_discover(e.world,&d,p));
  BTPos q=nd_altar(e.world);p=nd_center(q);
  assert(nd_fixed(e.world,q)&&nd_fixed(e.world,nd_gate())&&!nd_fixed(e.world,(BTPos){4110,30,2}));
  assert(!nd_can_wake(e.world,&d,p,3)&&nd_altar_use(&e,&d,p,q)==ND_SEALS);
  bag.seals=3;
  assert(nd_altar_use(&e,&d,p,q)==ND_READY&&bag.seals==0&&nd_can_wake(e.world,&d,p,3));
  double rest[4]={0};NDVec mob;double facing;
  assert(nd_spawn_candidate(e.world,3,0,&mob,&facing)&&nd_in(e.world,mob));
  assert(!strcmp(nd_kill(e.world,&d,p,mob,3,rest),"warden_heart")&&d.defeated&&rest[3]==18);
  assert(nd_altar_use(&e,&d,p,q)==ND_FULL);bag.room=1;
  assert(nd_altar_use(&e,&d,p,q)==ND_REWARD&&nd_altar_use(&e,&d,p,q)==ND_FINISHED&&bag.rewards==1);
  assert(nd_gate_use(&e,&d,nd_gate(),&p,&yaw)==ND_RETURNED&&p.x==1.5&&p.y==20.01&&p.z==1.5&&yaw==.75);
  d.has_back=1;d.back=(NDVec){10.5,20.01,10.5};
  p=nd_return_point(&e,&d);assert(p.x==11.5&&p.z==9.5&&nd_safe(&e,p));
 }
 puts("Depths portal, dry return fallback, seeded fortress, seals, warden and one-time reward passed.");
}
