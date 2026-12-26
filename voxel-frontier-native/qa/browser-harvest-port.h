/* Go harvest.go and Game.edit translated into a native block-edit adapter.
 * The backing world owns bounds/fixed-block checks, writes, water, revisions,
 * persistence, and the loot queue. btr_* is the same terrain seed authority. */
#ifndef VF_BROWSER_HARVEST_PORT_H
#define VF_BROWSER_HARVEST_PORT_H
#include "terrain-base-browser.h"
#include "browser-physics.h"

enum { BH_AIR=0,BH_GRASS=1,BH_DIRT=2,BH_LOG=4,BH_LEAVES=5,BH_SPRUCE_LEAVES=18,
       BH_WHEAT=30,BH_CARROT=33,BH_POTATO=34,BH_YOUNG_WHEAT=35,BH_YOUNG_CARROT=36,BH_YOUNG_POTATO=37,
       BH_TORCH=45,BH_DOOR=46,BH_DOOR_TOP=50,BH_DOOR_LAST=53,BH_LANTERN=55,
       BH_CROWN_RADIUS=3,BH_CROWN_SIDE=7,BH_CROWN_BYTES=7*7*64 };
enum {BH_DROP_PLAIN,BH_DROP_TOSSED};
typedef int (*BHRead)(void *world,BTPos at);
typedef int (*BHWrite)(void *world,BTPos at,int value);
typedef void (*BHEraseCrop)(void *world,BTPos at);
typedef void (*BHDrop)(void *world,BTPos at,const char *item,int n,int mode);
typedef double (*BHRand)(void *world);
typedef struct {
 uint32_t seed;
 int gen,spruce;
 void *ctx;
 BHRead block,edited;
 BHWrite raw;
 BHEraseCrop erase_crop;
 BHDrop drop;
 BHRand random;
} BHWorld;

static inline int bh_is_door(int b){return b>=BH_DOOR&&b<=BH_DOOR_LAST;}
static inline int bh_crop(int b){return b==BH_WHEAT||(b>=BH_CARROT&&b<=BH_YOUNG_POTATO);}
static inline int bh_soil(int b){return b==BH_DIRT||b==BH_GRASS;}
static inline int bh_full_top(int b){
 if(b>=80&&b<128&&(b-80)%8<7)return (b-80)%8==1||(b-80)%8==2;
 return bph_solid(b)&&!bh_is_door(b);
}
static inline const char *bh_crop_drop(int b){
 if(b==BH_WHEAT)return "wheat";
 if(b==BH_YOUNG_WHEAT)return "wheat_seeds";
 if(b==BH_CARROT||b==BH_YOUNG_CARROT)return "carrot";
 if(b==BH_POTATO||b==BH_YOUNG_POTATO)return "potato";
 return NULL;
}
static inline int bh_valid_crown(BTPos p){
 return p.y>=1&&p.y<64&&
  ((p.x>=-2048&&p.x<2048&&p.z>=-2048&&p.z<2048)||
   (p.x>=4096&&p.x<4864&&p.z>=-384&&p.z<384));
}
static inline int bh_old_spruce(BHWorld w,BTPos p){
 if(w.spruce||w.gen<2||btr_climate(w.seed,w.gen,p.x,p.z)!=BTR_SNOW||
    !btr_tree(w.seed,w.gen,p.x,p.z))return 0;
 int ground=btr_height(w.seed,w.gen,p.x,p.z);
 return p.y>ground&&p.y<=ground+7+(int)(btr_hash(p.x,42,p.z,w.seed)%2);
}

typedef void (*BHTreePaint)(void *ctx,BTPos pos,int block);
static inline void bh_tree_shape(BHWorld w,int x,int z,BHTreePaint put,void *ctx){
 int h=btr_height(w.seed,w.gen,x,z),bio=btr_climate(w.seed,w.gen,x,z);
 uint32_t form=btr_hash(x,42,z,w.seed),variant=btr_hash(x,94,z,w.seed)%100;
 int height=4+(int)(form%2),trunk=BH_LOG,leaf=BH_LEAVES;
 if(w.gen>=3){
  height=5+(int)(form%3);
  if(bio==BTR_SNOW){height=7+(int)(form%2);trunk=w.spruce?68:BH_LOG;leaf=BH_SPRUCE_LEAVES;}
  else if((w.gen>=4&&bio==BTR_BIRCH)||(w.gen==3&&variant<34)){trunk=20;leaf=21;height++;}
  else if((w.gen>=4&&bio==BTR_CHERRY)||(w.gen==3&&variant<50)){trunk=24;leaf=25;height=5;}
  else if((w.gen>=4&&bio==BTR_ACACIA)||(w.gen==3&&variant<68)){trunk=22;leaf=23;height=5;}
 }else if(w.gen>=2&&bio==BTR_SNOW)leaf=BH_SPRUCE_LEAVES;
 for(int y=h+1;y<=h+height;y++)put(ctx,(BTPos){x,y,z},trunk);
 if(leaf==BH_SPRUCE_LEAVES){
  int layers=w.gen>=3?5:4,lower=w.gen>=3?3:2;
  for(int dy=0;dy<=layers;dy++){
   int r=(layers-dy)/2+1;
   for(int dz=-r;dz<=r;dz++)for(int dx=-r;dx<=r;dx++)
    if(dx*dx+dz*dz<=r*r)put(ctx,(BTPos){x+dx,h+height-lower+dy,z+dz},leaf);
  }
  return;
 }
 int max=w.gen>=3?3:2;
 for(int dy=-1;dy<=2;dy++){
  if(trunk==22&&(dy==-1||dy==2))continue;
  int r=trunk==22?9:dy==2?2:5;
  for(int dz=-max;dz<=max;dz++)for(int dx=-max;dx<=max;dx++)
   if(dx*dx+dz*dz<=r)put(ctx,(BTPos){x+dx,h+height+dy,z+dz},leaf);
 }
}
static inline int bh_living_trunk(BHWorld w,int x,int z){
 int h=btr_height(w.seed,w.gen,x,z);
 for(int y=h+1;y<=h+8;y++){
  BTPos c={x,y,z};
  if(!w.edited(w.ctx,c)&&btr_is_trunk(w.block(w.ctx,c)))return 1;
 }
 return 0;
}
typedef struct {
 BTPos origin;
 int old,matched;
 uint8_t leaves[BH_CROWN_BYTES];
} BHCrown;
static inline int bh_crown_index(BHCrown *c,BTPos p){
 int x=p.x-c->origin.x+BH_CROWN_RADIUS,z=p.z-c->origin.z+BH_CROWN_RADIUS;
 if((unsigned)x>=BH_CROWN_SIDE||(unsigned)z>=BH_CROWN_SIDE||(unsigned)p.y>=64)return -1;
 return (p.y*BH_CROWN_SIDE+z)*BH_CROWN_SIDE+x;
}
static inline void bh_keep_leaf(void *ctx,BTPos p,int block){
 BHCrown *c=ctx;
 if(btr_eq(c->origin,p)&&c->old==block)c->matched=1;
 if(!btr_is_foliage(block)||!bh_valid_crown(p))return;
 int i=bh_crown_index(c,p);
 if(i>=0)c->leaves[i]=1;
}
static inline void bh_overlap_leaf(void *ctx,BTPos p,int block){
 BHCrown *c=ctx;
 if(!btr_is_foliage(block))return;
 int i=bh_crown_index(c,p);
 if(i>=0)c->leaves[i]=0;
}
static inline int bh_edit(BHWorld w,BTPos q,int replacement);
static inline int bh_remove_unsupported(BHWorld w,BTPos p,int block){
 BTPos below={p.x,p.y-1,p.z};
 if(!bh_crop(block)||bh_soil(w.block(w.ctx,below))||!bh_edit(w,p,BH_AIR))return 0;
 const char *item=bh_crop_drop(block);
 if(item&&w.drop)w.drop(w.ctx,p,item,1,BH_DROP_PLAIN);
 return 1;
}
static inline void bh_fell(BHWorld w,BTPos p,int old){
 if(!btr_tree(w.seed,w.gen,p.x,p.z)||bh_living_trunk(w,p.x,p.z))return;
 BHCrown c={.origin=p,.old=old};
 bh_tree_shape(w,p.x,p.z,bh_keep_leaf,&c);
 if(!c.matched)return;
 for(int x=p.x-6;x<=p.x+6;x++)for(int z=p.z-6;z<=p.z+6;z++){
  if((x==p.x&&z==p.z)||!btr_tree(w.seed,w.gen,x,z)||!bh_living_trunk(w,x,z))continue;
  bh_tree_shape(w,x,z,bh_overlap_leaf,&c);
 }
 /* Go's map iteration order is deliberately unspecified. Use a stable walk
  * through the same surviving canopy cells with identical per-leaf odds. */
 for(int i=0;i<BH_CROWN_BYTES;i++){
  if(!c.leaves[i])continue;
  BTPos q={p.x+i%BH_CROWN_SIDE-BH_CROWN_RADIUS,i/(BH_CROWN_SIDE*BH_CROWN_SIDE),
           p.z+i/BH_CROWN_SIDE%BH_CROWN_SIDE-BH_CROWN_RADIUS};
  if(w.edited(w.ctx,q)||!btr_is_foliage(w.block(w.ctx,q))||!bh_edit(w,q,BH_AIR))continue;
  if(w.random&&w.drop){
   double roll=w.random(w.ctx);
   if(roll<.012)w.drop(w.ctx,q,"apple",1,BH_DROP_TOSSED);
   else if(roll<.05)w.drop(w.ctx,q,"stick",1,BH_DROP_TOSSED);
  }
 }
}
static inline int bh_edit(BHWorld w,BTPos q,int replacement){
 int old=w.block(w.ctx,q),placed=w.edited(w.ctx,q);
 if(!w.raw(w.ctx,q,replacement))return 0;
 if(bh_is_door(old)&&!bh_is_door(replacement)){
  BTPos other={q.x,q.y+(old>=BH_DOOR_TOP?-1:1),q.z};
  int want=old+(old>=BH_DOOR_TOP?-4:4);
  if(w.block(w.ctx,other)==want)bh_edit(w,other,BH_AIR);
 }
 if(!placed&&btr_is_trunk(old)&&!btr_is_trunk(replacement))bh_fell(w,q,old);
 if(bh_crop(old)&&old!=replacement&&w.erase_crop)w.erase_crop(w.ctx,q);
 BTPos above={q.x,q.y+1,q.z};
 int support=w.block(w.ctx,above),full=bh_full_top(replacement);
 if(!bh_soil(replacement)&&bh_crop(support))bh_remove_unsupported(w,above,support);
 if(!full&&support>=BH_DOOR&&support<BH_DOOR_TOP){
  bh_edit(w,above,BH_AIR);
  if(w.drop)w.drop(w.ctx,above,"door",1,BH_DROP_PLAIN);
 }
 if(support==BH_LANTERN&&!full&&bh_edit(w,above,BH_AIR)&&w.drop)
  w.drop(w.ctx,above,"expedition_lantern",1,BH_DROP_TOSSED);
 if(!full&&support==BH_TORCH){
  bh_edit(w,above,BH_AIR);
  if(w.drop)w.drop(w.ctx,above,"torch",1,BH_DROP_PLAIN);
 }
 return 1;
}
#endif
