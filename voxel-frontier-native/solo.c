/* Standalone C simulation for the native preview. No SDL, Go, network or WebView. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "solo.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <wchar.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
#include <sys/syscall.h>
#endif
#endif

enum { EDITMAX=32768, LOG=4, PLANKS=7, BENCH=15, CHEST=31, KILN=14, WATER=16, STONE=3, AIR=0, ORE=10 };
typedef struct {double x,y,z;} V3;
typedef struct {int x,y,z;uint8_t b;} Edit;

static const char *const ids[80]={
 [1]="grass",[2]="dirt",[3]="stone",[4]="log",[5]="leaves",[6]="sand",[7]="planks",[8]="cobble",
 [9]="coal_ore",[10]="iron_ore",[13]="copper_ore",[14]="furnace",[15]="workbench",[16]="water",[17]="snow",
 [18]="spruce_leaves",[20]="birch_log",[21]="birch_leaves",[22]="acacia_log",[23]="acacia_leaves",
 [29]="emerald_ore",[31]="chest",[45]="torch",[55]="expedition_lantern",[68]="spruce_log",[28]="glass",[11]="gold_ore",[12]="diamond_ore",
 [19]="cactus",[24]="cherry_log",[25]="cherry_leaves",[26]="adobe",[27]="roof_tile",
 [54]="canvas",[58]="depths_glow",[63]="basalt",[64]="mossy_stone",[65]="mossy_brick",[69]="spruce_planks",[70]="birch_planks",[71]="acacia_planks",[72]="cherry_planks"
};
#include "catalog-browser.inc"
static VFState p;
static VFInput last;
static struct {int x,y,z,side_x,side_y,side_z,b; double fy;} hit;
static Edit edit[EDITMAX];
static unsigned edit_count;
static int edit_index[EDITMAX*2];
static char save_path[2048];
static int save_existing;
static double vy,hunger,notice_until,bandage_at,regen,starve;
enum { SOLO_TICK_HZ=60, SOLO_AFK_TICKS=30*SOLO_TICK_HZ };
static unsigned idle_ticks;
static int solo_afk(void){return idle_ticks>=SOLO_AFK_TICKS;}
static void solo_damage_event(double damage){
 if(!isfinite(damage)||damage<=0||p.hp<=0||solo_afk())return;
 p.hp-=damage;p.hit_damage=damage;p.hit_seq++;
}

static int grounded,on,jump_was,bench_x,bench_y,bench_z,tx,ty,tz,mining_slot=-1;
static int parity_mining_block,parity_mining_dur;
static char parity_mining_id[48];
static uint32_t rnd(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static uint32_t key(int x,int y,int z){return rnd((uint32_t)x*374761393u ^ (uint32_t)z*668265263u ^ (uint32_t)y*2246822519u);}
#include "qa/world-compose-cache.h"
static BPWorld parity_world;
static BPCache parity_cache;
static uint32_t parity_spawn_rng;
static unsigned parity_open_counter;
static LDWorld parity_depth_world(void){return (LDWorld){p.seed,parity_world.depths_legacy};}
static void parity_setup(uint32_t seed){
 parity_world=(BPWorld){.villages={.seed=seed,.gen=14,.frozen=bp_unmarked,.cell_state=bp_default_village},
  .spruce_species=1,.woven_caves=1};
 bpc_reset(&parity_cache);parity_spawn_rng=1234567u;parity_open_counter++;
}
#include "landscape.inc"
#include "new-landmarks.inc"
#include "new-loot.inc"
#include "building.inc"
#include "depths-terrain.inc"
static int terr(int x,int z){
 if(world_gen==2)return btr_height(p.seed,parity_world.villages.gen,x,z);
 if(world_gen)return geo_height(x,z);
 double a=(p.seed%1021)*.005;
 double h=22+4*sin(x*.037+a)+3*cos(z*.046-a)+2*sin((x+z)*.069)+1.6*cos(x*.109-z*.067);
 return (int)floor(h);
}
static int local_block(int x,int y,int z) {
 if(world_gen==2){
  if(y<0||y>=64)return AIR;
  if(!world_coord(x,z))return STONE;
  int cx=btr_div(x,16),cz=btr_div(z,16);
  const BPCCell *c=bpc_chunk(&parity_cache,&parity_world,1,cx,cz);
  return c?c->blocks[btr_index(x-cx*16,y,z-cz*16)]:STONE;
 }
 if(depth_x(x))return depth_world(x,y,z);
 if(world_gen)return world_voxel(x,y,z);
 if(y<0)return STONE;
 if(y>=64)return 0;
 int h=terr(x,z);
 if(y==h)return h<=20?6:1;
 if(y<h){
  if(y>=h-3)return h<=20?6:2;
  uint32_t k=key(x,y,z)%191u;
  if(y>=3&&y<=h-5&&k<6)return k<2?ORE:k==2?13:9;
  return STONE;
 }
 if(y<=18)return WATER;
 if(y>40)return 0;
 for(int cx=x-2;cx<=x+2;cx++)for(int cz=z-2;cz<=z+2;cz++){
  if(key(cx,1,cz)%105u||abs(cx)+abs(cz)<3)continue;
  int t=terr(cx,cz),dx=abs(cx-x),dz=abs(cz-z);if(t<=20||y>t+6)continue;
  if(!dx&&!dz&&y>t&&y<=t+4)return LOG;
  if(y>=t+3&&dx+dz<=(y==t+6?1:3))return 5;
 }
 return 0;
}
static unsigned address(int x,int y,int z){
 unsigned ix=key(x,y,z)&(EDITMAX*2-1);
 while(edit_index[ix]){
  Edit *e=&edit[edit_index[ix]-1];
  if(e->x==x&&e->y==y&&e->z==z)break;
  ix=(ix+1)&(EDITMAX*2-1);
 }return ix;
}
static int block(int x,int y,int z){unsigned ix=address(x,y,z);return edit_index[ix]?edit[edit_index[ix]-1].b:local_block(x,y,z);}
static int is_water(int b){return b==WATER||(b>=38&&b<=44);}
static void water_changed(int x,int y,int z,int old,int next);
static int put(int x,int y,int z,int b);
static inline int harvest_remove_unsupported(int x,int y,int z);
static int can_write_voxel(int x,int y,int z){
 return y>=1&&y<64&&world_coord(x,z)&&
  (world_gen!=2||(!ld_locked(parity_depth_world(),x,y,z)&&!nd_fixed(parity_depth_world(),(BTPos){x,y,z})));
}
static int can_write_door_pair(int x,int y,int z){
 if(!can_write_voxel(x,y,z)||!can_write_voxel(x,y+1,z))return 0;
 return edit_count+(!edit_index[address(x,y,z)])+(!edit_index[address(x,y+1,z)])<=EDITMAX;
}
static int put_raw(int x,int y,int z,int b){
 if(!can_write_voxel(x,y,z))return 0;
 unsigned ix=address(x,y,z);
 int old=on?(edit_index[ix]?edit[edit_index[ix]-1].b:local_block(x,y,z)):b;
 if(!edit_index[ix]){
  if(edit_count==EDITMAX)return 0;
  edit[edit_count]=(Edit){x,y,z,0};edit_index[ix]=++edit_count;
 }
 edit[edit_index[ix]-1].b=(uint8_t)b;p.revision++;if(on&&old!=b){water_changed(x,y,z,old,b);if(b==AIR)vf_scene_leaf_removed(&p,x,y,z,old);}return 1;
}
/* Gameplay is single-threaded. Preflight capacity and fixed cells for both
 * halves before changing either one; a full edit ledger must not orphan a panel. */
static int put_door_pair(int x,int y,int z,int low){
 if(!can_write_door_pair(x,y,z))return 0;
 return put_raw(x,y,z,low)&&put_raw(x,y+1,z,low?low+4:AIR);
}
#include "qa/browser-physics.h"
#include "qa/browser-ray-port.h"
static BPhPlayer parity_motion;
static int parity_substep,parity_jump_pending;
static int parity_read_block(void *ctx,int x,int y,int z){(void)ctx;return block(x,y,z);}
static BPhWorld parity_physics(void){return (BPhWorld){parity_read_block,NULL};}
static int solid_at(int x,int y,int z){int b=block(x,y,z);if(world_gen==2)return bph_solid(b)||is_shape(b)||(is_door(b)&&(b-46)%4<2);return b!=AIR&&!is_water(b)&&b!=D_MELT&&b!=45&&b!=55&&b!=30&&!(b>=33&&b<=37);}
static int collision(double x,double y,double z,double ht){
 if(y<0||y>66||!world_coord((int)floor(x),(int)floor(z)))return 1;
 if(world_gen==2)return bph_box(parity_physics(),(BPhVec){x,y,z},.29,ht);
 for(int i=(int)floor(x-.27);i<=(int)floor(x+.27);i++)
 for(int j=(int)floor(y+.0001);j<=(int)floor(y+ht-.0001);j++)
 for(int k=(int)floor(z-.27);k<=(int)floor(z+.27);k++){
  int b=block(i,j,k);
  if((is_shape(b)||is_door(b))?shape_overlap(b,i,j,k,x,y,z,ht):solid_at(i,j,k))return 1;
 }
 return 0;
}
static int reply(char *m,const char *s){if(m)snprintf(m,VF_TEXT,"%s",s?s:"");return s?0:1;}
static const WebTool *item_tool(const char *id){
 for(size_t i=0;i<sizeof(web_tools)/sizeof(*web_tools);i++)if(!strcmp(id,web_tools[i].id))return web_tools+i;
 return NULL;
}
static int item_life(const char *s){const WebTool *t=item_tool(s);return t?t->life:0;}
/* Preserve valid V1–V6 tools without minting their old maximum on new tools. */
static int old_item_life(const char *s){
 int max=item_life(s);if(!max)return 0;
 if(!strcmp(s,"fishing_rod"))return 64;
 if(!strncmp(s,"wood_",5))return 59;
 if(!strncmp(s,"stone_",6))return 131;
 if(!strncmp(s,"copper_",7))return 181;
 return max;
}
static int stack_limit(const char *id){
 return item_life(id)||!strcmp(id,"bucket")||!strcmp(id,"water_bucket")||!strcmp(id,"survey_compass")?1:64;
}
static int store(VFStack *bag,const char *id,int n){
 int life=item_life(id),limit=stack_limit(id);
 if(limit>1)for(int i=0;i<VF_SLOTS;i++)if(!strcmp(id,bag[i].id)){
  int take=64-bag[i].count;if(take>n)take=n;bag[i].count+=take;n-=take;if(!n)return 1;
 }
 for(int i=0;i<VF_SLOTS;i++)if(!bag[i].count){
  int take=n>limit?limit:n;snprintf(bag[i].id,sizeof(bag[i].id),"%s",id);
  bag[i].count=take;bag[i].durability=life;n-=take;if(!n)return 1;
 }
 return 0;
}
static void pop(VFStack *s,int n){s->count-=n;if(s->count<=0)memset(s,0,sizeof(*s));}
static int consume(VFStack *bag,const char *id,int n){
 for(int i=0;i<VF_SLOTS&&n;i++)if(!strcmp(id,bag[i].id)){
  int k=bag[i].count<n?bag[i].count:n;pop(&bag[i],k);n-=k;
 }
 return n==0;
}
static int block_from_item(const char *id){
 if(world_gen==2){
  static const char *const extra[]={"depths_stone","depths_brick","depths_glow",NULL,"depths_gate",NULL,"depths_cinder","depths_bark",NULL,"mossy_stone","mossy_brick","vine"};
  for(int i=0;i<12;i++)if(extra[i]&&!strcmp(id,extra[i]))return 56+i;
 }
 if(!strcmp(id,"depths_gate"))return D_GATE;
 int special=build_item(id);if(special)return special;
 if(!strcmp(id,"cobble"))return 8;
 for(int i=1;i<80;i++)if(ids[i]&&!strcmp(ids[i],id)&&i!=WATER)return i;
 return 0;
}
static const char *ore_loot(int b){return b==3?"cobble":b==9?"coal":b==1?"dirt":b==12?"diamond":b==29?"emerald":ids[b%80];}
static void aim(void){
 double cp=cos(last.pitch),dx=sin(last.yaw)*cp,dy=sin(last.pitch),dz=cos(last.yaw)*cp;
 if(world_gen==2){
  BRHit r=br_block_ray(parity_physics(),(BPhVec){p.x,p.y+p.eye,p.z},(BPhVec){dx,dy,dz},5);
  hit.b=r.id;p.target=r.id!=0;
  if(r.id){
   hit.x=r.block.x;hit.y=r.block.y;hit.z=r.block.z;hit.fy=p.y+p.eye+r.t*dy-r.block.y;
   hit.side_x=hit.x+r.normal.x;hit.side_y=hit.y+r.normal.y;hit.side_z=hit.z+r.normal.z;
   p.tx=hit.x;p.ty=hit.y;p.tz=hit.z;
  }
  return;
 }
 int lx=(int)floor(p.x),ly=(int)floor(p.y+p.eye),lz=(int)floor(p.z);hit.b=0;p.target=0;
 for(int i=1;i<=125;i++){
  double t=i*.04;
  int x=(int)floor(p.x+t*dx),y=(int)floor(p.y+p.eye+t*dy),z=(int)floor(p.z+t*dz);
  int b=block(x,y,z);
  if(b&&!is_water(b)&&(!(is_door(b)||is_shape(b))||point_inside(b,p.x+t*dx-x,p.y+p.eye+t*dy-y,p.z+t*dz-z))){
   hit.fy=p.y+p.eye+t*dy-y;hit.x=x;hit.y=y;hit.z=z;hit.b=b;hit.side_x=lx;hit.side_y=ly;hit.side_z=lz;
   p.target=1;p.tx=x;p.ty=y;p.tz=z;return;
  }
  lx=x;ly=y;lz=z;
 }
}
static int edited_block(int x,int y,int z);
static int workbench_ok(void){
 double d=(p.x-bench_x-.5)*(p.x-bench_x-.5)+(p.y-bench_y-.5)*(p.y-bench_y-.5)+(p.z-bench_z-.5)*(p.z-bench_z-.5);
 return (p.workbench||p.station==VS_BENCH)&&d<=(world_gen==2?20.25:21)&&block(bench_x,bench_y,bench_z)==BENCH;
}
#include "water.inc"
static void field_solo_site(int id,int x,int y,int z);
static void field_solo_amount(int id,int x,int z);
static int field_solo_drop_fish(const char *id);
static int field_natural_trunk(int b,int x,int y,int z);
static void solo_learn_item(const char *id);
static double parity_random(void);
static int parity_fishing_drop(const char *id);
#include "survival.inc"
#include "drops.inc"
static int parity_fishing_drop(const char *id){
 VFStack stack={.count=1};snprintf(stack.id,sizeof(stack.id),"%s",id);
 return add_drop(stack,p.x,p.y+.4,p.z,1.);
}
#include "homestead.inc"
#include "depths.inc"
#include "compass.inc"
#include "field-solo.inc"
#include "village-quest.inc"
static double parity_random(void){
 parity_spawn_rng^=parity_spawn_rng<<13;
 parity_spawn_rng^=parity_spawn_rng>>17;
 parity_spawn_rng^=parity_spawn_rng<<5;
 return parity_spawn_rng/4294967296.;
}
static double parity_ground(int x,int z){
 for(int y=63;y>=1;y--){
  int b=block(x,y,z);
  if(solid_at(x,y,z)&&!is_door(b)&&!btr_is_foliage(b)&&!btr_is_trunk(b)&&b!=67)
   return y+(is_shape(b)&&shape_state(b)==0?.5:1.);
 }
 return 2.;
}
static void spawn(void){
 parity_motion=(BPhPlayer){0};parity_substep=parity_jump_pending=0;
 p.x=.5;p.z=.5;p.y=terr(0,0)+1.001;p.eye=1.62;p.hp=20;p.food=20;
 if(world_gen==2){
  for(int i=0;i<240;i++){
   int x=0,z=0;
   if(i){double radius=4.+i*.5;x=(int)((parity_random()*2-1)*radius);z=(int)((parity_random()*2-1)*radius);}
   SVWorld w=parity_world.villages;
   if(w.gen>=2&&!w.frozen(w.ctx,btr_div(x,16),btr_div(z,16))&&terr(x,z)<23)continue;
   double y=parity_ground(x,z)+.01;
   if(!bph_box(parity_physics(),(BPhVec){x+.5,y,z+.5},.29,1.8)&&!bph_box(parity_physics(),(BPhVec){x+.5,y+1.8,z+.5},.29,.1)){
    p.x=x+.5;p.y=y;p.z=z+.5;return;
   }
  }
  p.y=50;return;
 }
 if(world_gen){
  for(int r=0;r<=13;r++)for(int z=-r;z<=r;z++)for(int x=-r;x<=r;x++){
   int h=terr(x,z);
   if(h<20||abs(h-terr(x+1,z))>2||abs(h-terr(x,z+1))>2||!solid_at(x,h,z)||solid_at(x,h+1,z)||solid_at(x,h+2,z))continue;
   p.x=x+.5;p.z=z+.5;p.y=h+1.001;return;
  }
 }
}

#include "new-import.inc"
static int edited_block(int x,int y,int z){
 return edit_index[address(x,y,z)]!=0||ni_base_edited(ni_stage,x,y,z);
}
static int inherited_empty_chest(int x,int y,int z){
 if(!ni_base_edited(ni_stage,x,y,z)||find_container(x,y,z)>=0)return 1;
 if(container_count>=VF_CONTAINERS)return 0;
 Container *c=&containers[container_count++];memset(c,0,sizeof(*c));
 c->x=x;c->y=y;c->z=z;c->b=CHEST;return 1;
}
/* Go learns only from successful craft, acquired physical loot, kiln
 * retrieval, and once on load. Chest transfers, trade and field supplies
 * themselves never teach a milestone. */
static void solo_learn_item(const char *id){
 if(world_gen!=2)return;
 if(!strcmp(id,"log")||!strcmp(id,"birch_log")||!strcmp(id,"acacia_log")||!strcmp(id,"cherry_log"))p.survival_flags|=1;
 if(!strcmp(id,"workbench"))p.survival_flags|=2;
 if(!strcmp(id,"wood_pick")||!strcmp(id,"stone_pick")||!strcmp(id,"copper_pick")||!strcmp(id,"iron_pick")||
    !strcmp(id,"gold_pick")||!strcmp(id,"diamond_pick"))p.survival_flags|=4;
 if(!strcmp(id,"torch"))p.survival_flags|=8;
 if(!strcmp(id,"iron_ingot")||!strcmp(id,"iron_axe")||!strcmp(id,"iron_sword")||!strcmp(id,"iron_pick"))p.survival_flags|=16;
}
static void solo_learn_bag(void){
 for(int i=0;i<VF_SLOTS;i++)if(p.bag[i].count)solo_learn_item(p.bag[i].id);
}
static void solo_shelter(void){
 if(world_gen!=2)return;
 int x=(int)floor(p.x),z=(int)floor(p.z);p.sheltered=0;
 for(int y=(int)floor(p.y+1.8);y<64&&y<(int)p.y+9;y++){
  int b=block(x,y,z);
  if((bph_solid(b)||is_shape(b))&&!is_door(b)&&!btr_is_foliage(b)){p.sheltered=1;break;}
 }
}
static int vf_open_internal(const char *path,int want_gen,uint32_t seed,int existing_only,char *m){
 if(on||!path||!*path||strlen(path)>=sizeof(save_path)-8)return reply(m,"Не удалось открыть сохранение");
 ni9_release();
 memset(&p,0,sizeof(p));memset(&last,0,sizeof(last));memset(edit_index,0,sizeof(edit_index));edit_count=0;container_count=0;drop_count=0;station_idx=-1; cast.active=0;notice_until=bandage_at=0;
 reset_water();route.valid=explored_count=0;memset(&field_solo,0,sizeof(field_solo));village_quest=(VFQuestSave){0};
 memset(&depths,0,sizeof(depths));melt_at=0;nd_runtime_reset();
 vy=hunger=regen=starve=0;idle_ticks=0;grounded=jump_was=0;mining_slot=-1; world_gen=0;discover=0;memset(col_cache,0,sizeof(col_cache));memset(place_cache,0,sizeof(place_cache));p.seed=seed;p.time=90;parity_setup(seed);spawn();eco_init(0);
 strcpy(save_path,path);
 NIDest files;
 if(!ni_guard(path,&files))return reply(m,"Для мира нужна обычная папка без системных путей и ссылок");
 int has_file=ni_member_exists(&files,files.main),has_base=ni_member_exists(&files,files.base);
 if(existing_only==1&&!has_file){ni_guard_close(&files);return reply(m,"Существующий файл мира не найден");}
 if(existing_only==2&&(has_file||has_base)){ni_guard_close(&files);return reply(m,"Мир уже существует");}
 FILE *f=has_file?ni_member(&files,files.main,0):NULL;
 ni_guard_close(&files);
 if(has_file&&!f)return reply(m,"Не удалось безопасно прочитать файл мира");
 int new_file=!has_file;save_existing=has_file;
 if(f){
  char prefix[7];
  size_t prefix_n=fread(prefix,1,sizeof(prefix),f);
  if(ferror(f)||fseek(f,0,SEEK_SET)!=0){fclose(f);return reply(m,"Не удалось прочитать мир");}
  if(prefix_n==sizeof(prefix)&&!memcmp(prefix,"VF-C-9\n",7)){
   fclose(f);int ok=ni9_open(path,m);
   if(!ok)return 0;
   build_traders(0);if(in_depths())guard_spawn();
   solo_learn_bag();solo_shelter();on=1;return reply(m,NULL);
  }
  unsigned n=0;char magic[12];int ok=fscanf(f,"%11s %u %lf %lf %lf %lf %lf %lf %u",magic,&p.seed,&p.x,&p.y,&p.z,&p.time,&p.hp,&p.food,&n)==9;
  int version=ok&&strlen(magic)==6&&!strncmp(magic,"VF-C-",5)?magic[5]-'0':0;
  if(ok&&!strcmp(magic,"VF-C-10"))version=10;
  ok=ok&&((version>=1&&version<=8)||version==10);
  ok=ok&&isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z)&&isfinite(p.hp)&&isfinite(p.food)&&isfinite(p.time)&&fabs(p.x)<8320&&fabs(p.z)<2048&&p.y>=0&&p.y<=66&&p.hp>=0&&p.hp<=20&&p.food>=0&&p.food<=20&&p.time>=0&&p.time<1e12&&n<=EDITMAX;
  if(ok&&version>=4)ok=fscanf(f,"%u %u",&world_gen,&discover)==2&&((version==8||version==10)?world_gen==2:world_gen<=1)&&discover<=15;
  if(ok)ok=world_coord((int)floor(p.x),(int)floor(p.z));
  if(ok&&world_gen==2){
   parity_setup(p.seed);
   if(version==10){char preset[8];int generation=0;ok=fscanf(f,"%7s %d",preset,&generation)==2&&!strcmp(preset,"VGEN1")&&generation==BTR_BALANCED_GEN;
    if(ok){parity_world.villages.gen=BTR_BALANCED_GEN;bpc_reset(&parity_cache);}
   }
  }
  for(unsigned i=0;i<n&&ok;i++){
   int x,y,z,b;ok=fscanf(f,"%d %d %d %d",&x,&y,&z,&b)==4&&b>=0&&(b<80||is_shape(b))&&put(x,y,z,b);
  }
  for(int j=0;j<VF_SLOTS&&ok;j++)ok=read_stack(f,&p.bag[j]);
  if(ok&&version>=2)ok=read_containers(f);
  if(ok&&version>=3)ok=read_ecosystem(f);
  if(ok&&version>=5)ok=read_depths(f);
  if(ok&&version>=6)ok=read_drops(f)&&load_routes(f);
  if(ok&&version>=7)ok=field_solo_read(f);
  if(ok&&(version==8||version==10)){
   char marker[8];int result=fscanf(f,"%7s",marker);
   if(result!=EOF||version==10){
    ok=result==1&&!strcmp(marker,"VSUR1")&&fscanf(f,"%u %d %d",&p.survival_flags,&p.deaths,&p.sheltered)==3&&
     p.survival_flags<=31&&p.deaths>=0&&(p.sheltered==0||p.sheltered==1)&&quest_read(f);
   }
  }
  if(ok&&version==7)ok=quest_read(f);
  fclose(f);if(!ok)return reply(m,"Сохранение не распознано; файл не изменён");
  restore_water();
  if(collision(p.x,p.y,p.z,1.8)&&!nd_runtime_repair())spawn();
 }else {
  if(has_base)return reply(m,"Импорт не завершён: по этому пути уже есть основа");
  /* Mode 3 is a request to create a Native-only balanced world, not a
     different gameplay mode. Existing mode 2 saves always retain Gen14. */
  world_gen=(unsigned)(want_gen==3?2:want_gen);
  if(want_gen==3){parity_world.villages.gen=BTR_BALANCED_GEN;bpc_reset(&parity_cache);}
  spawn();eco_init(!world_gen);
 }
 eco_rng=p.seed^0xbb64342fu;build_traders(new_file&&market_built);if(in_depths())guard_spawn();
 solo_learn_bag();solo_shelter();on=1;return reply(m,NULL);
}
int vf_open(const char *path,char *m){return vf_open_internal(path,0,184763u,0,m);}
int vf_open_existing(const char *path,char *m){return vf_open_internal(path,0,184763u,1,m);}
int vf_open_seed(const char *path,uint32_t seed,char *m){return vf_open_internal(path,1,seed,0,m);}
int vf_open_parity_seed(const char *path,uint32_t seed,char *m){return vf_open_internal(path,2,seed,0,m);}
/* Only names generated by this game's world picker, including pre-0.9 paths.
   No path traversal, symbolic links or arbitrary files are opened by listing. */
static int world_suffix(const char *leaf,const char *name){
 size_t n=strlen(leaf);if(strncmp(leaf,name,n))return 0;
 const char *p=name+n;if(!*p)return 1;if(*p++!='.')return 0;
 unsigned fields=0;
 while(*p){
  if(fields++>=2)return 0;
  size_t len=0;uint64_t value=0;
  while(*p>='0'&&*p<='9'){value=value*10+(unsigned)(*p++-'0');if(++len>10||value>UINT32_MAX)return 0;}
  if(!len)return 0;
  if(!*p)return 1;
  if(*p++!='.'||!*p)return 0;
 }
 return 0;
}
static void world_insert(VFWorldEntry *entries,size_t cap,int *n,const VFWorldEntry *v){
 int at=0;while(at<*n&&(entries[at].modified>v->modified||
    (entries[at].modified==v->modified&&strcmp(entries[at].path,v->path)<0)))at++;
 if((size_t)at>=cap)return;
 if((size_t)*n<cap)(*n)++;
 if(at+1<*n)memmove(entries+at+1,entries+at,(size_t)(*n-at-1)*sizeof(*entries));
 entries[at]=*v;
}
static int world_row(const char *base,const char *leaf,const char *name,const NIDest *files,uint64_t t,VFWorldEntry *entries,size_t cap,int *n){
 if(!world_suffix(leaf,name))return 0;
 VFWorldEntry v={0};size_t prefix=strlen(base)-strlen(leaf);
 if(prefix+strlen(name)>=sizeof(v.path)-12)return 0;
 memcpy(v.path,base,prefix);strcpy(v.path+prefix,name);v.modified=t;
#ifdef _WIN32
 FILE *in=ni_member(files,v.path,0);
#else
 FILE *in=ni_member(files,name,0);
#endif
 if(!in)return 0;
 char magic[12]={0};int read=fscanf(in,"%11s",magic);unsigned seed=0;
 int balanced=read==1&&!strcmp(magic,"VF-C-10");
 if(read!=1||(!balanced&&(strlen(magic)!=6||strncmp(magic,"VF-C-",5)||magic[5]<'1'||magic[5]>'9'))){fclose(in);return 0;}
 v.balanced=balanced;
 if((balanced||magic[5]!='9')&&fscanf(in,"%u",&seed)==1){v.seed=seed;v.seed_known=1;}
 fclose(in);world_insert(entries,cap,n,&v);return 1;
}
int vf_list_worlds(const char *base,VFWorldEntry *entries,size_t cap,char *msg){
 if(!base||!entries||!cap||cap>256)return reply(msg,"Не удалось показать миры"),-1;
 NIDest d;if(!ni_guard(base,&d))return reply(msg,"Не удалось открыть папку миров"),-1;
 const char *leaf=strrchr(base,'/'),*back=strrchr(base,92);
 if(back&&(!leaf||back>leaf))leaf=back;
 leaf=leaf?leaf+1:base;
 int n=0;
#ifdef _WIN32
 wchar_t pattern[2100];char glob[2100];size_t prefix=strlen(d.main);
 const char *slash=strrchr(d.main,92);if(slash)prefix=(size_t)(slash-d.main+1);
 if(prefix+2>=sizeof(glob)){ni_guard_close(&d);return -1;}
 memcpy(glob,d.main,prefix);glob[prefix]='*';glob[prefix+1]=0;
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,glob,-1,pattern,2100)>0){
  WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW(pattern,&fd);
  if(h!=INVALID_HANDLE_VALUE){
   do{
    char name[2100];if(fd.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
    if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,fd.cFileName,-1,name,2100,NULL,NULL)<=0)continue;
    uint64_t t=((uint64_t)fd.ftLastWriteTime.dwHighDateTime<<32)|fd.ftLastWriteTime.dwLowDateTime;
    world_row(base,leaf,name,&d,t,entries,cap,&n);
   }while(FindNextFileW(h,&fd));
   FindClose(h);
  }
 }
#else
 int fd=dup(d.dirfd);DIR *dir=fd>=0?fdopendir(fd):NULL;
 if(!dir){if(fd>=0)close(fd);ni_guard_close(&d);return reply(msg,"Не удалось открыть список миров"),-1;}
 struct dirent *de;while((de=readdir(dir))!=NULL){
  if(!world_suffix(leaf,de->d_name))continue;
  struct stat st;if(fstatat(d.dirfd,de->d_name,&st,AT_SYMLINK_NOFOLLOW)!=0||!S_ISREG(st.st_mode))continue;
  uint64_t t=(uint64_t)st.st_mtime*1000000000u+(uint64_t)st.st_mtim.tv_nsec;
  world_row(base,leaf,de->d_name,&d,t,entries,cap,&n);
 }
 closedir(dir);
#endif
 ni_guard_close(&d);reply(msg,NULL);return n;
}
static int vf_create_world_mode(const char *base,uint32_t seed,char *created,size_t cap,char *msg,int mode){
 if(on||!base||!created||cap<32)return reply(msg,"Не удалось создать мир");
 char path[2048];
 for(unsigned k=0;k<1000;k++){
  int n=k?snprintf(path,sizeof(path),"%s.%u.%u",base,seed,k):snprintf(path,sizeof(path),"%s.%u",base,seed);
  if(n<0||(size_t)n>=sizeof(path)-12||(size_t)n>=cap)return reply(msg,"Слишком длинный путь");
  NIDest d;if(!ni_guard(path,&d))return reply(msg,"Не удалось открыть папку миров");
  int occupied=ni_member_exists(&d,d.main)||ni_member_exists(&d,d.base)||ni_member_exists(&d,d.temp)||ni_member_exists(&d,d.base_temp);
  ni_guard_close(&d);if(occupied)continue;
  if(!vf_open_internal(path,mode,seed,2,msg))return 0;
  /* Atomic first publication: even another process picking this same seed
     cannot overwrite an existing world. Do not enter play until written. */
  if(!vf_save(msg)){on=0;ni9_release();return 0;}
  memcpy(created,path,(size_t)n+1);return 1;
 }
 return reply(msg,"Слишком много миров с этим сидом. Выбери другой");
}
int vf_create_world(const char *base,uint32_t seed,char *created,size_t cap,char *msg){return vf_create_world_mode(base,seed,created,cap,msg,3);}
int vf_create_classic_world(const char *base,uint32_t seed,char *created,size_t cap,char *msg){return vf_create_world_mode(base,seed,created,cap,msg,2);}

int vf_pref_read(const char *path,char *data,size_t capacity,size_t *size){
 if(!data||!size||capacity<2||capacity>512)return 0;
 NIDest d;if(!ni_guard(path,&d))return 0;
 FILE *f=ni_member(&d,d.main,0);ni_guard_close(&d);if(!f)return 0;
 size_t n=fread(data,1,capacity,f);int ok=!ferror(f)&&n<capacity&&feof(f);
 fclose(f);if(!ok)return 0;*size=n;return 1;
}
static int pref_record(const char *data,size_t size){
 return data&&size>=8&&size<=192&&!memcmp(data,"VFSET1 ",7)&&data[size-1]=='\n';
}
static int profile_record(const char *data,size_t size){
 if(!data||size<51||size>114||data[size-1]!='\n')return 0;
 const char *nl=memchr(data,'\n',size);if(!nl||nl==data||nl-data>64||size-(size_t)(nl-data)!=50)return 0;
 if(vf_chat_char_count(data,(size_t)(nl-data))<=0)return 0;
 for(int i=1;i<=48;i++){char c=nl[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return 0;}
 return 1;
}
static int guarded_sidecar_write(const char *path,const char *data,size_t size,int profile){
 ni_storage_clear();
 if(!(profile?profile_record(data,size):pref_record(data,size)))return ni_storage_fail("record",EINVAL);
 NIDest d;if(!ni_guard(path,&d))return ni_storage_fail("dir",ni_storage_code());
 int has=ni_member_exists(&d,d.main);
 if(has){
  FILE *old=ni_member(&d,d.main,0);char previous[512];
  if(!old){ni_storage_fail("read-old",ni_storage_code());ni_guard_close(&d);return 0;}
  size_t n=fread(previous,1,sizeof(previous),old);int ok=!ferror(old)&&n<sizeof(previous)&&
   (profile?profile_record(previous,n):(n>=7&&!memcmp(previous,"VFSET1 ",7)));
  fclose(old);if(!ok){ni_storage_fail("invalid-old",EINVAL);ni_guard_close(&d);return 0;}
 }
 FILE *f=ni_member(&d,d.temp,1);if(!f){ni_storage_fail("temp",ni_storage_code());ni_guard_close(&d);return 0;}
 int ok=fwrite(data,1,size,f)==size;
 if(!ok)ni_storage_fail("write",ni_storage_code());
 if(!ni_sync_close(f))ok=0;
 if(ok)ok=has?ni_replace(&d,d.temp,d.main):ni_publish_new(&d,d.temp,d.main);
 if(!ok)ni_remove_member(&d,d.temp);
 ni_guard_close(&d);return ok;
}
int vf_pref_write(const char *path,const char *data,size_t size){return guarded_sidecar_write(path,data,size,0);}
int vf_profile_write(const char *path,const char *data,size_t size){return guarded_sidecar_write(path,data,size,1);}
static void explore(void){
 if(!world_gen||in_depths()||p.station==VS_TRADE)return;
 int x=(int)floor(p.x),z=(int)floor(p.z),y=(int)floor(p.y);GeoColumn *c=column(x,z);
 if(!(discover&EXP_SETTLEMENT)&&c->site.valid&&c->site.kind==GEOVILLAGE&&fabs(p.y-c->site.y)<6){
  discover|=EXP_SETTLEMENT;solo_tell("Дневник: поселение найдено",2.6);
 }
 if(!(discover&EXP_CAVE)&&c->cave_y&&y<c->h-4&&y>=c->cave_y&&y<c->cave_high){
  discover|=EXP_CAVE;solo_tell("Дневник: пещера исследована",2.6);
 }
 if(!(discover&EXP_OBSERVATORY)&&c->site.valid&&c->site.kind==GEOOBS&&fabs(p.y-c->site.y)<6){
  discover|=EXP_OBSERVATORY;solo_tell("Дневник: найдена обсерватория",2.6);
 }
}
static void spend_food(double n){
 if(p.food<=0)return;
 hunger+=n;
 while(hunger+1e-9>=50&&p.food>0){hunger=fmax(0,hunger-50);p.food=fmax(0,p.food-1);}
 if(p.food<=0)hunger=0;
}
static void satiety(double dt,double effort,int sprint,int wet,int crouch){
 if(solo_afk())return;
 if(p.food<=0){
  starve+=dt;
  if(starve+1e-9>=25){starve=fmax(0,starve-25);solo_damage_event(1);solo_tell("Голод",2);}
  return;
 }
 starve=0;regen+=dt;
 if(regen+1e-9>=5){
  regen=0;
  if(p.hp<20&&p.food>=15){p.hp=fmin(20,p.hp+1);spend_food(10);}
 }
 spend_food(dt*(.30+(wet?.75:crouch?.25:sprint?1.25:.55)*fmax(0,fmin(1,effort))));
}
static int mining_tier(int b){
 if(is_shape(b))return material_number(b)==0;
 switch(b){
 case 10:case 13:return 2;
 case 11:case 12:case 29:return 3;
 case 3:case 8:case 9:case 14:case D_STONE:case D_BRICK:case D_GLOW:case 64:case 65:case 66:return 1;
 default:return 0;
 }
}
static double mining_seconds(int b){
 if(is_shape(b)){
  double full=material_number(b)==0?2.4:1.;int st=shape_state(b);
  return st<=1?full*.55:st>=3?full*.8:full;
 }
 if(world_gen==2&&b==68)return 1.;
 switch(b){
 case 1:case 2:case 6:return .5;
 case 3:case 8:case 64:case 65:case 66:return 2.4;
 case 4:case 15:case 68:return 1.6;
 case 5:return .3;
 case 9:return 2.5;case 10:return 3;case 11:return 3.3;case 12:return 3.6;case 13:return 2.8;
 case 14:return 2;case 67:return .24;
 default:return 1.;
 }
}
static int building_wood(int b){
 return is_shape(b)?material_number(b)>0:(is_door(b)||b==4||b==7||b==20||b==22||b==24||b==68||(b>=69&&b<=72));
}
static const char *parity_mining_drop(int b){
 const char *shape=build_drop(b);if(shape)return shape;
 if(btr_is_foliage(b))return NULL;
 switch(b){
 case 1:return "dirt";
 case 3:return "cobble";
 case 9:return "coal";
 case 12:return "diamond";
 case 29:return "emerald";
 case 30:return "wheat";
 case 32:return "planks";
 case 33:case 36:return "carrot";
 case 34:case 37:return "potato";
 case 35:return "wheat_seeds";
 case 56:return "depths_stone";case 57:return "depths_brick";case 58:return "depths_glow";
 case 60:return "depths_gate";case 62:return "depths_cinder";case 63:return "depths_bark";
 case 65:return "mossy_stone";case 66:return "mossy_brick";case 67:return "vine";
 default:return b>0&&b<80?ids[b]:NULL;
 }
}
static void parity_spawn_mining_drop(int x,int y,int z,const char *id,int count){
 if(!id||!count)return;
 VFStack item={.count=count};snprintf(item.id,sizeof(item.id),"%s",id);
 double dx=parity_random()*.5+.25,dz=parity_random()*.5+.25;
 add_drop(item,x+dx,y+.32,z+dz,1.75);
}
#include "harvest-browser.inc"
static void strike(double dt) {
 if(!last.attack){p.progress=0;mining_slot=-1;return;}
 if(mob_strike()||!hit.b||hit.y<1){p.progress=0;mining_slot=-1;return;}
 VFStack *s=&p.bag[last.slot];
 const WebTool *t=item_tool(s->id);
 int pick=strstr(s->id,"_pick")!=NULL,axe=strstr(s->id,"_axe")!=NULL;
 int required=mining_tier(hit.b),tier=pick&&t?t->tier:0;
 if(world_gen==2&&(hit.b==D_MELT||hit.b==D_LOCK||hit.b==D_ALTAR||(hit.b==D_GATE&&in_depths())||
    depth_locked_block(hit.x,hit.y,hit.z,hit.b))){
  p.progress=0;mining_slot=-1;return;
 }
 if(tier<required){p.progress=0;mining_slot=-1;solo_tell("Нужна кирка лучше",1);return;}
 if(strstr(s->id,"_sword")||!strcmp(s->id,"depths_blade")){p.progress=0;mining_slot=-1;return;}
 double cost=mining_seconds(hit.b)/(t&&((pick&&required)||(axe&&building_wood(hit.b)))?t->speed:1.);
 if(hit.x!=tx||hit.y!=ty||hit.z!=tz||mining_slot!=last.slot||
    (world_gen==2&&(parity_mining_block!=hit.b||parity_mining_dur!=s->durability||strcmp(parity_mining_id,s->id)))){
  p.progress=0;tx=hit.x;ty=hit.y;tz=hit.z;mining_slot=last.slot;
  parity_mining_block=hit.b;parity_mining_dur=s->durability;
  snprintf(parity_mining_id,sizeof(parity_mining_id),"%s",s->id);
 }
 p.progress+=dt/cost;
 if(p.progress<1)return;
 p.progress=0;
 int b=hit.b;
 if(depth_locked_block(hit.x,hit.y,hit.z,b)){solo_tell("Блок принадлежит бастиону",1.5);return;}
 if(world_gen!=2&&harvest_crop(hit.x,hit.y,hit.z,b))return;
 int cont=find_container(hit.x,hit.y,hit.z);
 if(world_gen==2&&b==CHEST&&cont<0){
  if(!inherited_empty_chest(hit.x,hit.y,hit.z)){solo_tell("Слишком много ёмкостей",1.5);return;}
  cont=ensure_container(hit.x,hit.y,hit.z,b);
  if(cont<0){solo_tell("Слишком много ёмкостей",1.5);return;}
 }
 if(cont>=0&&container_nonempty(&containers[cont])){solo_tell("Сначала забери содержимое",2);return;}
 if(world_gen!=2&&is_door(b)){
  int lo=b<50?hit.y:hit.y-1,other=hit.y==lo?lo+1:lo;
  if(is_door(block(hit.x,other,hit.z))&&(!can_write_door_pair(hit.x,lo,hit.z)||!put(hit.x,other,hit.z,AIR)))return;
 }
 int natural=!edited_block(hit.x,hit.y,hit.z);
 /* Match Go's raw World.Edits lookup for the order only, before mining
  * creates the live edit. Frozen bytes and other naturalness rules stay put. */
 int field_natural=natural&&!(world_gen==2&&ni_base_edit_recorded(ni_stage,hit.x,hit.y,hit.z));
 if(!put(hit.x,hit.y,hit.z,AIR))return;
 field_solo_mined(b,hit.x,hit.y,hit.z,field_natural);
 spend_food(.80);
 if(cont>=0)remove_container(cont);
 if(world_gen==2){
  if(b==30||b==33||b==34)harvest_count++;
  int n=(b==30||b==33||b==34||(is_shape(b)&&shape_state(b)==2))?2:1;
  parity_spawn_mining_drop(hit.x,hit.y,hit.z,b==LOG&&natural&&harvest_legacy_spruce(hit.x,hit.y,hit.z)?"spruce_log":parity_mining_drop(b),n);
  if(b==30)parity_spawn_mining_drop(hit.x,hit.y,hit.z,"wheat_seeds",2);
  if(b==1&&parity_random()<.23)parity_spawn_mining_drop(hit.x,hit.y,hit.z,"wheat_seeds",1);
  if(btr_is_foliage(b)){if(parity_random()<.22)parity_spawn_mining_drop(hit.x,hit.y,hit.z,"apple",1);
   else if(parity_random()<.25)parity_spawn_mining_drop(hit.x,hit.y,hit.z,"stick",1);}
  if(s->durability&&strcmp(s->id,"fishing_rod")&&--s->durability==0)pop(s,1);
  return;
 }
 const char *id=build_drop(b);if(!id)id=b==D_GATE?"depths_gate":b==D_STONE||b==D_BRICK?"cobble":ore_loot(b);
 if(id&&b!=5&&b!=18&&b!=21&&b!=23&&b!=25){
  int n=is_shape(b)&&shape_state(b)==2?2:1;
  if(!loot_item(id,n)&&drop_count<DROP_MAX-VF_SLOTS){
   VFStack mined={.count=n};snprintf(mined.id,sizeof(mined.id),"%s",id);
   add_drop(mined,hit.x+.5,hit.y+.20,hit.z+.5,1.5);
  }
 }
 unsigned roll=key(hit.x,hit.y,hit.z)%10000u;
 if(b==1&&roll<2300)loot_item("wheat_seeds",1);
 if(b==5||b==18||b==21||b==23||b==25){
  if(roll<2200)loot_item("apple",1);
  else if(roll<4150)loot_item("stick",1);
 }
 if(s->durability&&strcmp(s->id,"fishing_rod")&&--s->durability==0)pop(s,1);
}
static void resolve_death(void){
 if(p.hp>0)return;
 if(world_gen==2&&p.deaths<INT_MAX)p.deaths++;
 int left=death_drops();
 if(in_depths()){leave_depths();p.hp=20;p.food=20;}else spawn();
 route.valid=0;
 vy=0;p.station=VS_NONE;station_idx=-1;p.workbench=0;
 clear_cast();airless=hunger=regen=starve=0;
 player_hit_at=p.time+4;
 solo_tell(left?"Вещи остались на месте смерти":"Возрождение",4);
}
void vf_tick(const VFInput *in,int steps){
 if(!on||!in)return;
 VFInput previous=last;
 last=*in;if(last.slot<0||last.slot>8)last.slot=0;
 last.pitch=isfinite(last.pitch)?(float)fmax(-1.55,fmin(last.pitch,1.55)):0;
 if(!isfinite(last.yaw))last.yaw=0;
 if(!isfinite(last.forward))last.forward=0;
 if(!isfinite(last.strafe))last.strafe=0;
 int input=last.active||last.forward||last.strafe||last.jump||last.attack||last.crouch||
  last.yaw!=previous.yaw||last.pitch!=previous.pitch||last.slot!=previous.slot;
 if(input)idle_ticks=0;
 if(last.slot!=previous.slot&&cast.active)clear_cast();
 double f=fmax(-1,fmin(last.forward,1)),s=fmax(-1,fmin(last.strafe,1)),n=fmax(1,hypot(f,s));
 int jumping=last.jump&&!jump_was;
 if(world_gen==2&&jumping)parity_jump_pending=1;
 if(steps>0)jump_was=last.jump;
 for(int i=0;i<steps&&i<5;i++){
  double dt=1.0/SOLO_TICK_HZ, height=last.crouch?1.45:1.8;
  if(!input&&!solo_afk())idle_ticks++;
  /* The world clock and passive block simulation continue; an AFK
     player is not moved, targeted, damaged or eligible to recover drops. */
  if(solo_afk()){
   if(bandage_at>p.time)bandage_at+=dt;
   if(player_hit_at>p.time)player_hit_at+=dt;
   if(player_attack_at>p.time)player_attack_at+=dt;
   p.time+=dt;tick_water(dt);tick_drops(dt);tick_containers(dt);farm_tick();
   if(world_gen==2){modern_frame++;depths_tick(dt);}
   continue;
  }
  if(world_gen==2){
  int sim_step=0;
   if(++parity_substep>=3){
    sim_step=1;
    double ox=p.x,oz=p.z;parity_substep=0;
    parity_motion.pos=(BPhVec){p.x,p.y,p.z};parity_motion.vy=vy;parity_motion.ground=grounded;
    BPhInput control={f,s,last.yaw,last.jump||parity_jump_pending,last.crouch,last.sprint,last.auto_jump};
    parity_jump_pending=0;
    BPhResult result=bph_step(parity_physics(),&parity_motion,control,p.food,.05);
    p.x=parity_motion.pos.x;p.y=parity_motion.pos.y;p.z=parity_motion.pos.z;
    p.eye=parity_motion.crouch?1.27:1.62;vy=parity_motion.vy;grounded=parity_motion.ground;
    if(result.fall_damage>0)solo_damage_event(result.fall_damage);
    if(p.y<1||p.y>72||!world_coord((int)floor(p.x),(int)floor(p.z))){double hp=p.hp,food=p.food;spawn();p.hp=hp;p.food=food;vy=0;}
    if(hypot(f,s)>.01&&p.hp>0)field_solo_walk(ox,oz);
    satiety(.05,result.effort,result.sprint,result.wet,parity_motion.crouch);
   }
   resolve_death();
   p.time+=dt;tick_water(dt);tick_drops(dt);tick_containers(dt);tick_fishing();farm_tick();wildlife(dt);depths_tick(dt);resolve_death();aim();
   if(sim_step)strike(.05);
   else if(!last.attack){p.progress=0;mining_slot=-1;}
   explore();route_tick();
   continue;
  }
  if(!collision(p.x,p.y,p.z,height))p.eye=height-.18;else height=p.eye+.18;
  double ox=p.x,oz=p.z;
  int sprint=last.sprint&&f>0&&p.food>2&&!last.crouch;
  double speed=last.crouch?1.65:sprint?5.9:4.3;
  int wet=water_at(p.x,p.y+.5,p.z);
  if(wet)speed*=.65;
  double dx=(sin(last.yaw)*f+cos(last.yaw)*s)*speed*dt/n;
  double dz=(cos(last.yaw)*f-sin(last.yaw)*s)*speed*dt/n;
  int step_up=0,blocked=0;
  if(!collision(p.x+dx,p.y,p.z,height))p.x+=dx;
  else if(grounded&&fabs(dx)>.0002&&!collision(p.x,p.y+.501,p.z,height)&&!collision(p.x+dx,p.y+.501,p.z,height)){p.y+=.501;p.x+=dx;step_up=1;}
  else if(fabs(dx)>.0002)blocked=1;
  if(!collision(p.x,p.y,p.z+dz,height))p.z+=dz;
  else if(grounded&&!step_up&&fabs(dz)>.0002&&!collision(p.x,p.y+.501,p.z,height)&&!collision(p.x,p.y+.501,p.z+dz,height)){p.y+=.501;p.z+=dz;step_up=1;}
  else if(fabs(dz)>.0002)blocked=1;
  if(last.auto_jump&&grounded&&!step_up&&blocked&&fabs(f)+fabs(s)>.05&&
      !collision(p.x,p.y+1.02,p.z,height)&&!collision(p.x+dx*7,p.y+1.02,p.z+dz*7,height))jumping=1;
  if((grounded&&jumping)||(wet&&last.jump))vy=wet?3.0:6.9;
  jumping=0;vy=fmax(wet?-2.1:-22,vy-(wet?3:20)*dt);
  double yy=p.y+vy*dt;
  if(!collision(p.x,yy,p.z,height)){p.y=yy;grounded=0;}else{
   double good=p.y,bad=yy;
   for(int k=0;k<10;k++){double mid=(good+bad)*.5;if(collision(p.x,mid,p.z,height))bad=mid;else good=mid;}
   p.y=good;
   if(vy<0){grounded=1;if(vy<-10)solo_damage_event((-vy-9)*.85);}
   vy=0;
  }
  if(p.hp>0)field_solo_walk(ox,oz);
  satiety(dt,hypot(p.x-ox,p.z-oz)/(speed*dt),sprint,wet,last.crouch);
  resolve_death();
  p.time+=dt;
  tick_water(dt);tick_drops(dt);tick_containers(dt);tick_fishing();farm_tick();wildlife(dt);depths_tick(dt);resolve_death();aim();strike(dt);explore();route_tick();
 }
 if(!workbench_ok()){p.workbench=0;if(p.station==VS_BENCH)p.station=VS_NONE;}
 if((p.station==VS_CHEST||p.station==VS_KILN)&&!valid_container()){p.station=VS_NONE;station_idx=-1;}
 if(p.time>=notice_until)p.notice[0]=0;
 solo_shelter();
}
static int weather_at(uint32_t seed,double at,int biome,int dimension){
 if(dimension||biome==BIO_DESERT||rnd((uint32_t)(uint64_t)floor(at/180)*0x8da6b343u ^ 77u*0xd8163841u ^ seed)%100>=27)return VF_CLEAR;
 return biome==BIO_SNOW?VF_SNOW:VF_RAIN;
}
void vf_state(VFState *out){if(out){
 *out=p;out->world_gen=(int)world_gen;out->afk=solo_afk();out->field=field_solo_view();station_snapshot(out);ecosystem_snapshot(out);out->quest=quest_view();
 if(world_gen==2&&in_depths())for(int i=0;i<nd_shot_count&&out->actor_count<VF_ACTORS;i++){
  NDShot shot=nd_shots[i];
  if(hypot(hypot(shot.p.x-p.x,shot.p.y-p.y),shot.p.z-p.z)<36)
   out->actors[out->actor_count++]=(VFActor){.x=(float)shot.p.x,.y=(float)shot.p.y,.z=(float)shot.p.z,.type=shot.cue==ND_EMBER?17:18,.yaw=(float)shot.yaw,.pitch=(float)shot.pitch};
 }
 for(int i=0;i<drop_count&&out->actor_count<VF_ACTORS;i++){
  const NativeDrop *d=drops+i;
  if(fabs(p.x-d->x)<32&&fabs(p.z-d->z)<32&&fabs(p.y-d->y)<32)
   out->actors[out->actor_count++]=(VFActor){.x=(float)d->x,.y=(float)d->y,.z=(float)d->z,.type=5};
 }
 if(route.valid){out->route_kind=route.kind;out->route_x=route.x;out->route_y=route.y;out->route_z=route.z;}
 out->route_history=explored_count;
 for(int i=0;i<explored_count;i++){
  Place a=explored_marks[i];out->journal[i]=(VFJournalMark){a.kind,a.x,a.y,a.z};
 }
 if(explored_count)route_id(explored_marks[explored_count-1],out->route_return_id);
 out->oxygen=fmax(0,20*(1-airless/12));
 out->bandage_wait=fmax(0,bandage_at-p.time);out->fish_open=cast.active&&cast.deep;
 if(out->target){
  int b=block(out->tx,out->ty,out->tz);const char *id=is_door(b)?"door":b==D_GATE?"depths_gate":b==D_ALTAR?"depths_altar":is_shape(b)?build_drop(b):b>0&&b<80?ids[b]:NULL;
  snprintf(out->target_name,sizeof(out->target_name),"%s",id?id:"");
 }
 out->dimension=in_depths();out->depth_wins=(int)depths.wins;out->depth_prize=(int)depths.prize;
 if(world_gen==2)out->depth_progress=(nd_progress.visited?1u:0u)|(nd_progress.discovered?2u:0u)|
  (nd_progress.ready?4u:0u)|(nd_progress.defeated?8u:0u)|(nd_progress.reward?16u:0u)|(parity_world.depths_legacy?32u:0u);
 if(world_gen&&!out->dimension){int x=(int)floor(p.x),z=(int)floor(p.z);GeoColumn *c=column(x,z);
  out->biome=c->biome;out->world_gen=(int)world_gen;out->discover=(int)discover;
  static int prior_x=65535,prior_z=65535,prior_kind;static unsigned prior_open;
  if(x!=prior_x||z!=prior_z||prior_open!=parity_open_counter){
   Place nearby=site_at(x,z);prior_kind=nearby.valid?nearby.kind:0;
   prior_x=x;prior_z=z;prior_open=parity_open_counter;
  }
  out->landmark=prior_kind;
  {
   int cx=nfdiv(x,32),cz=nfdiv(z,32);
   static uint32_t last_seed;static unsigned last_open;static int last_cx=65535,last_cz=65535;static Place village,observatory;
   if(cx!=last_cx||cz!=last_cz||p.seed!=last_seed||last_open!=parity_open_counter){
    village=nearest_site(x,z,GEOVILLAGE);observatory=nearest_site(x,z,GEOOBS);last_seed=p.seed;last_cx=cx;last_cz=cz;last_open=parity_open_counter;
   }
   if(village.valid){out->market=1;out->market_x=village.x;out->market_z=village.z;}
   if(observatory.valid){out->survey=1;out->survey_x=observatory.x;out->survey_z=observatory.z;}
  }
 }
 if(world_gen==2&&out->dimension){
  int x=(int)floor(p.x),z=(int)floor(p.z);
  LDWorld dw=parity_depth_world();BTPos local=ld_local(ld_fort(dw),(BTPos){x,0,z});
  out->landmark=(x>=4105&&x<=4124&&abs(z)<=8)?4:
   (local.x>=4145&&local.x<=4208&&abs(local.z)<=15)?5:
   (!dw.legacy&&ld_rectdist(local.x,local.z,4144,-15,4209,15)<=55)?6:7;
 }
 out->weather=weather_at(p.seed,p.time,out->biome,out->dimension);
}}
int vf_chunk(int cx,int cz,uint8_t *dst){
 if(!on||!dst||cx < -128||cx>532||cz < -128||cz>127||!world_coord(cx*16,cz*16))return 0;
 if(world_gen==2){
  const BPCCell *c=bpc_chunk(&parity_cache,&parity_world,1,cx,cz);
  if(!c)return 0;
  memcpy(dst,c->blocks,VF_CHUNK);
  for(unsigned i=0;i<edit_count;i++){
   const Edit *e=&edit[i];int x=e->x-cx*16,z=e->z-cz*16;
   if((unsigned)x<16&&(unsigned)z<16)dst[btr_index(x,e->y,z)]=e->b;
  }
  return 1;
 }
 for(int y=0;y<64;y++)for(int z=0;z<16;z++)for(int x=0;x<16;x++)dst[(y*16+z)*16+x]=(uint8_t)block(cx*16+x,y,cz*16+z);
 return 1;
}
int vf_recipes(VFRecipe *dst,int max_count){
 if(!dst||max_count<=0)return 0;
 int n=(int)(sizeof(web_recipes)/sizeof(*web_recipes));
 if(n>max_count)n=max_count;
 memcpy(dst,web_recipes,(size_t)n*sizeof(VFRecipe));
 return n;
}
static int use_bandage(VFStack *held,char *msg){
 if(p.hp>=20)return reply(msg,"Здоровье полное");
 if(p.time<bandage_at)return reply(msg,"Подожди перед второй перевязкой");
 bandage_at=p.time+12;p.hp=fmin(20,p.hp+5);pop(held,1);solo_tell("Рана перевязана",2);return reply(msg,NULL);
}
/* Return -1 for a non-food item. Mode 2 follows the Go use action's food,
 * healing and meat poisoning rules without changing old native worlds. */
static int parity_eat(VFStack *held,char *msg){
 char id[48];snprintf(id,sizeof(id),"%s",held->id);
 int fish=!strcmp(id,"raw_fish")||!strcmp(id,"cooked_fish"),potato=!strcmp(id,"potato");
 int raw=!strcmp(id,"raw_meat");
 int points=food_points(id);if(!points)return -1;
 if(!strcmp(id,"cooked_meat"))points=8;
 if(!strcmp(id,"carrot")||potato)points=3;
 if(p.food>=20&&(fish||potato||p.hp>=20))return reply(msg,"Ты сыт");
 pop(held,1);p.food=fmin(20,p.food+points);
 if(raw){
  if(parity_random()<.35){
   if(!solo_afk()&&p.time>=player_hit_at){solo_damage_event(2);player_hit_at=p.time+.35;}
   solo_tell("Сырое мясо: отравление",2);
  }
 }else if(!fish&&!potato)p.hp=fmin(20,p.hp+1);
 return reply(msg,NULL);
}
static int parity_piece_overlap(int b,int x,int y,int z,BPhVec pos,double radius,double height){
 if(is_shape(b)||is_door(b)){
  Box parts[2];int n=geometry(b,parts);
  for(int k=0;k<n;k++){
   Box a=parts[k];
   if(is_door(b)?bph_overlap(pos,radius,height,x+a.ax,y+a.ay,z+a.az,x+a.bx,y+a.by,z+a.bz):
      bph_shape_overlap(pos,radius,height,x+a.ax,y+a.ay,z+a.az,x+a.bx,y+a.by,z+a.bz))return 1;
  }
  return 0;
 }
 return fabs(pos.x-x-.5)<radius+.5&&fabs(pos.z-z-.5)<radius+.5&&pos.y<y+1&&pos.y+height>y;
}
static int parity_piece_blocked(int b,int x,int y,int z){
 if(parity_piece_overlap(b,x,y,z,(BPhVec){p.x,p.y,p.z},.29,p.eye<1.5?1.5:1.8))return 1;
 for(int i=0;i<MOB_LIMIT;i++){
  Creature *m=mobs+i;if(!m->alive)continue;
  int resident=m->kind>=TRADER_FARM&&m->kind<=TRADER_MASON;
  if(resident&&!is_door(b))continue;
  double r=.53,h=m->kind==MOB_SHEEP?1.15:.95;
  if(m->kind==MOB_ZOMBIE){r=.42;h=1.85;}
  if(resident){r=.32;h=1.9;}
  if(guard_bit(m->kind)){r=nd_encounters[m->kind-D_GUARDIAN].radius;h=nd_encounters[m->kind-D_GUARDIAN].height;}
  if(parity_piece_overlap(b,x,y,z,(BPhVec){m->x,m->y,m->z},r,h))return 1;
 }
 return 0;
}
static int parity_vine_support(int x,int y,int z){
 static const int offsets[5][3]={{-1,0,0},{1,0,0},{0,0,-1},{0,0,1},{0,1,0}};
 for(int i=0;i<5;i++){
  int b=block(x+offsets[i][0],y+offsets[i][1],z+offsets[i][2]);
  if(i==4&&b==67)return 1;
  if((bph_solid(b)||is_shape(b))&&!is_door(b)&&b!=CHEST&&b!=32)return 1;
 }
 return 0;
}
static int vf_action_internal(int kind,const char *id,int from,int to,char *msg){
 if(!on)return reply(msg,"Мир закрыт");
 idle_ticks=0;
 if(kind>=VA_FIELD_ACCEPT&&kind<=VA_FIELD_CLAIM)return field_solo_action(kind,id,msg);
 if(kind>=VA_QUEST_ACCEPT&&kind<=VA_QUEST_DELIVER)return quest_action(kind,msg);
 if(kind==VA_CLOSE){p.workbench=0;p.station=VS_NONE;station_idx=-1;return reply(msg,NULL);}
 if(kind==VA_TRADE)return buy_offer(id,msg);
 if((kind>=VA_CHEST_PUT&&kind<=VA_TAKE_HALF)||kind==VA_CHEST_MOVE_ONE||kind==VA_CHEST_MOVE_HALF)return station_action(kind,from,to,msg);
 if(kind==VA_SWAP||kind==VA_SWAP_ONE||kind==VA_SWAP_HALF){
  if(from<0||from>=VF_SLOTS||to<0||to>=VF_SLOTS)return reply(msg,"Нет ячейки");
  if(kind!=VA_SWAP){
   if(id&&*id&&strcmp(id,p.bag[from].id))return reply(msg,"Стопка изменилась");
   int ok=move_stack(p.bag+from,p.bag+to,kind==VA_SWAP_ONE?1:2,msg);
   if(ok&&from!=to&&cast.active&&(cast.slot==from||cast.slot==to))clear_cast();
   return ok;
  }
  if(from!=to){
   VFStack *a=&p.bag[from],*b=&p.bag[to];
   if(a->count&&b->count&&!strcmp(a->id,b->id)&&stack_limit(a->id)>1){
    int k=a->count<64-b->count?a->count:64-b->count;b->count+=k;pop(a,k);
   }else{VFStack temp=*a;*a=*b;*b=temp;}
  }
  if(from!=to&&cast.active&&(cast.slot==from||cast.slot==to))clear_cast();
  return reply(msg,NULL);
 }
 if(kind==VA_ROUTE_RETURN)return route_return(id,msg);
 if(kind==VA_DROP)return drop_held(from,msg);
 if(kind==VA_CRAFT&&id){
  for(size_t i=0;i<sizeof(web_recipes)/sizeof(*web_recipes);i++){
   const VFRecipe *r=&web_recipes[i];if(strcmp(id,r->id))continue;
   if(r->workbench&&!workbench_ok())return reply(msg,"Нужен верстак");
   VFStack bag[VF_SLOTS];memcpy(bag,p.bag,sizeof(bag));
   if(!strcmp(r->id,"planks")){
    const char *logs[]={"log","birch_log","acacia_log","cherry_log","spruce_log"};
    int ok=0;for(size_t k=0;k<sizeof(logs)/sizeof(*logs)&&!ok;k++)ok=consume(bag,logs[k],1);
    if(!ok)return reply(msg,"Нужно бревно");
   }else for(int k=0;k<r->ingredients;k++)if(!consume(bag,r->cost[k].id,r->cost[k].count))
    return reply(msg,"Не хватает ресурсов");
   if(!store(bag,r->id,r->count))return reply(msg,"Нет места в рюкзаке");
   memcpy(p.bag,bag,sizeof(bag));solo_learn_item(r->id);return reply(msg,NULL);
  }return reply(msg,"Нет рецепта");
 }
 if(kind==0){
  if(world_gen==2){
   if(from<0||from>=9)return reply(msg,"Неверный слот");
   last.slot=from;p.station=VS_NONE;p.workbench=0;station_idx=-1;
  }
  aim();
  VFStack *held=&p.bag[last.slot];
  int interact=1;
  if(world_gen==2){
   double cp=cos(last.pitch);
   BRHit close=br_block_ray(parity_physics(),(BPhVec){p.x,p.y+p.eye,p.z},
    (BPhVec){sin(last.yaw)*cp,sin(last.pitch),cos(last.yaw)*cp},4.5);
   interact=close.id!=0&&close.block.x==hit.x&&close.block.y==hit.y&&close.block.z==hit.z;
  }
  if(world_gen!=2&&!strcmp(held->id,"survey_compass"))return route_use(msg);
  if(interact&&(hit.b==D_GATE||hit.b==D_ALTAR))return depths_use(hit.b,msg);
  if(!strcmp(held->id,"fishing_rod"))return fish_use(msg);
  if(world_gen==2){clear_cast();if(!strcmp(held->id,"survey_compass"))return route_use(msg);}
  int actor=aim_creature(4.5);
  if(world_gen!=2){
   if(actor>=0&&actor<3)return trade_open(actor,msg);
   if(seedlings(held->id)&&hit.b&&soil(hit.x,hit.y,hit.z)&&hit.side_y==hit.y+1)return plant(held,msg);
   if(!strcmp(held->id,"wheat_seeds"))return reply(msg,"Посади семена на верх земли");
   if(!strcmp(held->id,"bandage"))return use_bandage(held,msg);
  }
  if(interact&&is_door(hit.b)){
   int y=hit.b>=50?hit.y-1:hit.y;
   int low=block(hit.x,y,hit.z),up=block(hit.x,y+1,hit.z);
   if(low<46||low>49||up!=low+4)return reply(msg,"Дверь повреждена");
   int toggled=low<48?low+2:low-2;
   if(world_gen==2?(parity_piece_blocked(toggled,hit.x,y,hit.z)||parity_piece_blocked(toggled+4,hit.x,y+1,hit.z)):
      toggled<48&&(shape_overlap(toggled,hit.x,y,hit.z,p.x,p.y,p.z,p.eye+.18)||
      shape_overlap(toggled+4,hit.x,y+1,hit.z,p.x,p.y,p.z,p.eye+.18)))return reply(msg,"Мешает игрок");
   if(!put_door_pair(hit.x,y,hit.z,toggled))return reply(msg,"Не удалось повернуть дверь");
   return reply(msg,NULL);
  }
  if(!strcmp(held->id,"bucket")||!strcmp(held->id,"water_bucket"))return bucket_use(held,msg);
  if(world_gen==2&&!(interact&&hit.b==CHEST)&&actor>=0&&actor<3)return trade_open(actor,msg);
  if(interact&&hit.b==BENCH){bench_x=hit.x;bench_y=hit.y;bench_z=hit.z;p.workbench=1;p.station=VS_BENCH;return reply(msg,NULL);}
  if(interact&&(hit.b==CHEST||hit.b==KILN)){
   if(world_gen==2&&hit.b==CHEST&&nd_eq((BTPos){hit.x,hit.y,hit.z},nd_loot(parity_depth_world()))&&!nd_progress.defeated)
    return reply(msg,"Сундук защищён печатью стража");
   int from_obs=hit.b==CHEST&&obs_cache_at(hit.x,hit.y,hit.z)&&!(discover&EXP_CACHE);
   if(hit.b==CHEST){
    int x,z;
    if(!inherited_empty_chest(hit.x,hit.y,hit.z)||
       (world_gen!=2&&chest_adjacent(hit.x,hit.y,hit.z,&x,&z)==1&&!inherited_empty_chest(x,hit.y,z)))
     return reply(msg,"Слишком много ёмкостей");
   }
   int opened=open_container(hit.x,hit.y,hit.z,hit.b,msg);
   if(opened&&from_obs){
    Container *c=&containers[station_idx];
    if(world_gen!=2){
     if(!c->bag[0].count)c->bag[0]=(VFStack){"torch",4,0};
     if(!c->bag[1].count)c->bag[1]=(VFStack){"copper_ingot",2,0};
    }
    discover|=EXP_CACHE|EXP_OBSERVATORY;solo_tell("Дневник: тайник обсерватории",3);
   }
   return opened;
  }
  if(world_gen==2){
   if(seedlings(held->id)&&hit.b&&soil(hit.x,hit.y,hit.z)&&hit.side_y==hit.y+1){
    int planted=plant(held,msg);if(planted||!strcmp(held->id,"wheat_seeds"))return planted;
   }
   if(!strcmp(held->id,"wheat_seeds"))return reply(msg,"Посади семена на землю");
   if(!strcmp(held->id,"bandage"))return use_bandage(held,msg);
   int eat=parity_eat(held,msg);if(eat>=0)return eat;
  }
  int food=food_points(held->id);
  if(food){if(p.food>=20)return reply(msg,"Ты сыт");p.food=fmin(20,p.food+food);pop(held,1);solo_tell("Поел",1.5);return reply(msg,NULL);}
  int b=block_from_item(held->id),x=hit.side_x,y=hit.side_y,z=hit.side_z;
  if(!b||!hit.b)return reply(msg,"Выбери блок и наведи на грань");
  if(world_gen==2&&is_shape(b)){
   int m=material_number(b),s=shape_state(b);
   if(s>=3)b=shape_code(m,face_stairs(last.yaw));
   else if(is_shape(hit.b)&&material_number(hit.b)==m&&
    ((shape_state(hit.b)==0&&y>hit.y)||(shape_state(hit.b)==1&&y<hit.y))){
    x=hit.x;y=hit.y;z=hit.z;b=shape_code(m,2);
   }else{
    s=(y<hit.y||(y==hit.y&&hit.fy>.5))?1:0;
    int old=block(x,y,z);
    if(is_shape(old)&&material_number(old)==m&&shape_state(old)<=1&&shape_state(old)!=s)s=2;
    b=shape_code(m,s);
   }
  }else if(is_shape(b)&&shape_state(b)==0&&is_shape(hit.b)&&material_number(b)==material_number(hit.b)&&shape_state(hit.b)<2){
   int lower=shape_state(hit.b)==0,vertical=(lower&&last.pitch<0&&hit.fy>.42)||(!lower&&last.pitch>0&&hit.fy<.58);
   if(vertical){x=hit.x;y=hit.y;z=hit.z;b=shape_code(material_number(b),2);}
  }
  int combine=is_shape(b)&&shape_state(b)==2;
  if(!combine&&((world_gen==2?(block(x,y,z)!=AIR&&!is_water(block(x,y,z))):solid_at(x,y,z))||
     abs(x-hit.x)+abs(y-hit.y)+abs(z-hit.z)!=1))return reply(msg,"Выбери свободную грань");
  if(world_gen!=2&&is_shape(b)&&!combine){
   int s=shape_state(b);
   if(s>=3)b=shape_code(material_number(b),face_stairs(last.yaw));
   else if(y<hit.y||(y==hit.y&&hit.fy>.5))b=shape_code(material_number(b),1);
  }
  if(is_door(b)){
   if(y<1||y>62||block(x,y,z)!=AIR||block(x,y+1,z)!=AIR||
      !(world_gen==2?bh_full_top(block(x,y-1,z)):solid_at(x,y-1,z)))
    return reply(msg,"Нужен проём высотой два блока");
   int door=abs(face_stairs(last.yaw)-3)<=1?DOOR_Z:DOOR_X;
   if(world_gen==2?(parity_piece_blocked(door,x,y,z)||parity_piece_blocked(door+4,x,y+1,z)):
      shape_overlap(door,x,y,z,p.x,p.y,p.z,p.eye+.18)||shape_overlap(door+4,x,y+1,z,p.x,p.y,p.z,p.eye+.18))return reply(msg,"Мешает игрок");
   if(!put_door_pair(x,y,z,door))return reply(msg,"Не удалось поставить дверь");
   pop(held,1);return reply(msg,NULL);
  }
  if(world_gen==2?(b!=67&&parity_piece_blocked(b,x,y,z)):shape_overlap(b,x,y,z,p.x,p.y,p.z,p.eye+.18))return reply(msg,"Мешает игрок");
  if(world_gen==2&&b==67&&(block(x,y,z)!=AIR||!parity_vine_support(x,y,z)))return reply(msg,"Лиане нужна сухая стена или опора сверху");
  if((b==45||b==55||b==D_GATE)&&
     (((world_gen!=2||b!=45)&&block(x,y,z)!=AIR)||
      !(world_gen==2?bh_full_top(block(x,y-1,z)):solid_at(x,y-1,z))))return reply(msg,"Нужна сухая твёрдая опора снизу");
  if(world_gen!=2&&b==D_GATE&&in_depths())return reply(msg,"В глубинах уже есть выход");
  if(b==CHEST&&!allow_chest(x,y,z))return reply(msg,"Двойной сундук не может иметь третью половину");
  if(!put(x,y,z,b))return reply(msg,"Нельзя поставить блок");
  if(b==45)field_solo_site(VF_F_TORCHES,x,y,z);
  pop(held,1);return reply(msg,NULL);
 }
 return reply(msg,"Нет действия в этой сборке");
}
int vf_action(int kind,const char *id,int from,int to,char *msg){
 int ok=vf_action_internal(kind,id,from,to,msg);
 if(on&&ok)solo_shelter();
 return ok;
}
int vf_save(char *msg){
 if(!on)return reply(msg,"Мир закрыт");
 solo_shelter();
 ni_storage_clear();
 if(ni_stage)return ni9_save(msg);
 NIDest files;if(!ni_guard(save_path,&files)){ni_storage_fail("dir",ni_storage_code());return ni_storage_reply(msg,"Не удалось открыть папку мира");}
 FILE *f=ni_member(&files,files.temp,1);
 if(!f){ni_storage_fail("temp",ni_storage_code());ni_guard_close(&files);return ni_storage_reply(msg,"Не удалось создать временный файл");}
 int balanced=world_gen==2&&parity_world.villages.gen==BTR_BALANCED_GEN;
 int ok=fprintf(f,"VF-C-%d %u %.17g %.17g %.17g %.17g %.4f %.4f %u\n",balanced?10:world_gen==2?8:7,p.seed,p.x,p.y,p.z,p.time,p.hp,p.food,edit_count)>=0;
 if(ok)ok=fprintf(f,"%u %u\n",world_gen,discover)>=0;
 if(ok&&balanced)ok=fprintf(f,"VGEN1 %d\n",BTR_BALANCED_GEN)>=0;
 for(unsigned i=0;i<edit_count&&ok;i++)ok=fprintf(f,"%d %d %d %u\n",edit[i].x,edit[i].y,edit[i].z,edit[i].b)>=0;
 for(int i=0;i<VF_SLOTS&&ok;i++){VFStack *s=&p.bag[i];ok=fprintf(f,"%s %d %d\n",s->count?s->id:"-",s->count,s->durability)>=0;}
 if(ok)ok=write_containers(f)&&write_ecosystem(f)&&write_depths(f)&&write_drops(f)&&save_routes(f)&&field_solo_write(f);
 if(ok&&world_gen==2)ok=fprintf(f,"VSUR1 %u %d %d\n",p.survival_flags,p.deaths,p.sheltered)>=0;
 if(ok)ok=quest_write(f);
 if(!ok)ni_storage_fail("write",ni_storage_code());
 if(!ni_sync_close(f))ok=0;
 if(ok)ok=save_existing?ni_replace(&files,files.temp,files.main):ni_publish_new(&files,files.temp,files.main);
 if(!ok)ni_remove_member(&files,files.temp);
 ni_guard_close(&files);
 if(!ok)return ni_storage_reply(msg,"Не удалось сохранить мир. Старый файл не изменён");
 save_existing=1;return reply(msg,NULL);
}
int vf_close(char *msg){if(!vf_save(msg))return 0;on=0;ni9_release();return 1;}

#include "console-native.inc"
