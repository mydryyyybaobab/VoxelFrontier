#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>
static void at(double x,double y,double z){p.x=x;p.y=y;p.z=z;vy=0;grounded=1;}
static void tick(int n,VFInput in){while(n-->0)vf_tick(&in,1);}
static int count(const char *id){
 int n=0; for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,id))n+=p.bag[i].count;
 return n;
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open(argv[1],msg));
 for(int z=38;z<=52;z++)for(int x=-4;x<=4;x++){
  assert(put(x,42,z,STONE));
  for(int y=43;y<47;y++)assert(put(x,y,z,AIR));
 }
 at(.5,43.001,44.5);next_spawn=1e8;
 assert(loot_item("wood_pick",1));p.bag[0].durability=11;
 assert(vf_action(VA_DROP,NULL,0,0,msg)&&drop_count==1&&count("wood_pick")==0);
 tick(35,(VFInput){0});assert(drop_count==1);
 assert(vf_close(msg)&&vf_open(argv[1],msg));
 assert(drop_count==1&&drops[0].item.durability==11);
 at(.5,43.001,42.5);tick(20,(VFInput){0});assert(drop_count==1);
 at(.5,43.001,44.5);tick(2,(VFInput){0});
 assert(drop_count==0&&p.bag[0].durability==11);
 assert(put(0,43,45,DOOR_X));
 Box door[2];assert(geometry(DOOR_X,door)==1);
 double thinz=45+.5*(door[0].az+door[0].bz);
 double thinx=.5*(door[0].ax+door[0].bx);
 assert(drop_blocked(thinx,43.1,thinz,.11,.24));
 at(.5,43.001,44.8);
 assert(vf_action(VA_DROP,NULL,0,0,msg));
 assert(drops[0].z<thinz);
 int k=drop_count;assert(loot_item("cobble",42));p.hp=0;tick(1,(VFInput){0});
 assert(p.hp==20&&drop_count==k+1&&!count("cobble"));
 assert(vf_close(msg)&&vf_open(argv[1],msg)&&drop_count==k+1);
 at(.5,43.001,44.8);tick(70,(VFInput){0});
 assert(count("cobble")==42&&count("wood_pick")==1);
 int pick_slot=0;while(pick_slot<VF_SLOTS&&strcmp(p.bag[pick_slot].id,"wood_pick"))pick_slot++;
 assert(pick_slot<VF_SLOTS&&p.bag[pick_slot].durability==11);
 assert(!drop_count);
 at(.5,43.001,44.8);assert(vf_action(VA_DROP,NULL,pick_slot,0,msg));
 p.time+=301;tick(1,(VFInput){0});assert(drop_count==0);
 p.food=20;p.hp=20;hunger=0;idle_ticks=0;
 for(int i=0;i<60*59;i++)satiety(1./60,1,0,0,0);
 assert(p.food==19);
 hunger=0;p.food=20;
 for(int i=0;i<60*70;i++)satiety(1./60,0,1,0,0);
 assert(p.food==20);
 idle_ticks=0;p.food=0;p.hp=10;starve=0;
 for(int i=0;i<60*25;i++)satiety(1./60,1,1,0,0);
 assert(p.hp==9);idle_ticks=SOLO_AFK_TICKS;satiety(50,1,1,0,0);assert(p.hp==9);
 int found=0;
 for(int period=0;period<60;period++){
  int g=weather_at(p.seed,period*180.,BIO_MEADOW,0);
  if(g==VF_RAIN){found=1;assert(weather_at(p.seed,period*180.,BIO_SNOW,0)==VF_SNOW);assert(weather_at(p.seed,period*180.,BIO_DESERT,0)==VF_CLEAR);assert(weather_at(p.seed,period*180.,BIO_SNOW,1)==VF_CLEAR);}
 }
 assert(found);
 for(int mode=VF_RAIN;mode<=VF_SNOW;mode++){
  minx=-40;minz=0;memset(upper,0,sizeof(upper));state.weather=mode;state.time=500;
  for(int i=0;i<SW*SH;i++){frame[i]=0xff000000;depth[i]=1000;}
  precipitation((V){.5f,45.f,44.5f},(V){0,0,1},(V){1,0,0},(V){0,1,0});
  int pixels=0;for(int i=0;i<SW*SH;i++)pixels+=frame[i]!=0xff000000;assert(pixels>20);
  memset(upper,63,sizeof(upper));
  for(int i=0;i<SW*SH;i++)frame[i]=0xff000000;
  precipitation((V){.5f,45.f,44.5f},(V){0,0,1},(V){1,0,0},(V){0,1,0});
  for(int i=0;i<SW*SH;i++)assert(frame[i]==0xff000000);
 }
 assert(vf_close(msg));
 char expedition[2048];snprintf(expedition,sizeof(expedition),"%s-exp",argv[1]);
 assert(vf_open_seed(expedition,184763,msg));
 at(.5,43.0,.5);bench_x=1;bench_y=43;bench_z=0;
 assert(put(bench_x,bench_y,bench_z,BENCH));p.workbench=1;
 assert(loot_item("glass",1)&&loot_item("copper_ingot",2));
 assert(vf_action(VA_CRAFT,"survey_compass",0,0,msg));
 int slot=0;while(slot<9&&strcmp(p.bag[slot].id,"survey_compass"))slot++;assert(slot<9);
 last.slot=slot;assert(vf_action(VA_USE,NULL,slot,0,msg));
 if(!route.valid){assert(explored_count);assert(vf_action(VA_USE,NULL,slot,0,msg));}
 Place a=route;assert(a.valid);
 at(a.x+.5,a.y+1.,a.z+.5);route_tick();assert(!route.valid&&marked(a));
 at(a.x+40.,a.y+1.,a.z+.5);
 assert(vf_action(VA_ROUTE_RETURN,NULL,0,0,msg)&&same_place(a,route));
 assert(vf_close(msg)&&vf_open(expedition,msg)&&same_place(a,route)&&marked(a));
 assert(count("survey_compass")==1&&vf_close(msg));
 puts("OK: compass recipe, discovery, return and route persist.");
 puts("OK: drops and death recovery persist; durability, timeout, closed door, hunger, rain/snow roof occlusion.");
}
