/* Current generation village road exits, including the occupied-ramp veto
 * and the older one-direction grade when dry repair is not applicable. */
#ifndef STRUCTURE_CROSSROADS_RAMPS_H
#define STRUCTURE_CROSSROADS_RAMPS_H
#include "structure-crossroads-browser.h"

enum {SR_FIRST=25,SR_LAST=34,SR_COUNT=SR_LAST-SR_FIRST+1};
typedef int (*SRVeto)(void *,int,int,int);  /* village grid cell x/z, side */
typedef void (*SRRemember)(void *,int,int,int);
typedef struct {
 SVWorld world;
 void *ctx;
 SRVeto veto;
 SRRemember remember;
} SRWorld;
typedef int SRGrade[SR_COUNT][3];

static inline void sr_road(SVVillage v,int side,int *sign,int *shift){
 SXGrammar g=sx_grammar(v.biome);
 *sign=side==0?-1:1;*shift=side==0?g.left_shift:g.right_shift;
}
static inline int sr_height(SVWorld w,SVVillage v,int turn,int t,int band,int sign,int shift,int *out){
 int x=t*sign,z=shift+band;sx_rotate(&x,&z,turn);x+=v.x;z+=v.z;
 if(x<-SC_LIMIT||x>=SC_LIMIT||z<-SC_LIMIT||z>=SC_LIMIT||
    w.frozen(w.ctx,btr_div(x,SC_CS),btr_div(z,SC_CS)))return 0;
 *out=btr_height(w.seed,w.gen,x,z)-v.y;
 return 1;
}
static inline int sr_clamp(int x,int lo,int hi){return sx_max(lo,sx_min(hi,x));}

static inline int sr_dry(SRWorld w,SVVillage v,int turn,int side,SRGrade result){
 if(v.biome==BTR_COAST||!w.veto||!w.world.frozen||
    w.veto(w.ctx,btr_div(v.x,SV_FRONTIER_GRID),btr_div(v.z,SV_FRONTIER_GRID),side))return 0;
 int sign,shift;sr_road(v,side,&sign,&shift);
 int legacy[SR_COUNT]={0},exit[3],broken=0;
 for(int t=28;t<=SR_LAST;t++){
  int natural;
  if(!sr_height(w.world,v,turn,t,0,sign,shift,&natural))return 0;
  int prev=legacy[t-SR_FIRST-1];
  legacy[t-SR_FIRST]=sr_clamp(natural,prev-1,prev+1);
 }
 for(int i=0;i<3;i++){
  int next;
  if(!sr_height(w.world,v,turn,SR_LAST+1,i-1,sign,shift,&next)||v.y+next<SC_SEA||
     sc_abs(next)>SR_COUNT+1)return 0;
  exit[i]=next;broken|=sc_abs(next-legacy[SR_COUNT-1])>1;
 }
 if(!broken)return 0;
 int lo=sx_max(exit[0],sx_max(exit[1],exit[2]))-1;
 int hi=sx_min(exit[0],sx_min(exit[1],exit[2]))+1;
 if(lo<=hi){
  int last=sr_clamp(legacy[SR_COUNT-1],lo,hi);
  for(int i=0;i<3;i++)exit[i]=last;
 }
 for(int i=0;i<3;i++){
  int prev=0;
  for(int j=0;j<SR_COUNT;j++){
   int distance=SR_COUNT-1-j+(lo>hi);
   int miny=sx_max(prev-1,exit[i]-distance),maxy=sx_min(prev+1,exit[i]+distance);
   if(miny>maxy)return 0;
   int step=sr_clamp(legacy[j],miny,maxy);
   result[j][i]=step;prev=step;
  }
 }
 return 1;
}
static inline void sr_local(uint8_t *blocks,int x0,int z0,SVVillage v,int turn,int x,int y,int z,unsigned id){
 sx_rotate(&x,&z,turn);
 sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},x,y,z,id);
}
static inline void sr_apply_dry(uint8_t *blocks,SVWorld w,SVVillage v,int x0,int z0,int turn,int side,SRGrade grade){
 int sign,shift;sr_road(v,side,&sign,&shift);
 for(int j=0;j<SR_COUNT;j++){
  int t=SR_FIRST+j;
  for(int i=0;i<3;i++){
   int step=grade[j][i];
   if(t<27&&step==0)continue;
   int x=t*sign,z=shift+i-1,dx=x,dz=z;
   sx_rotate(&dx,&dz,turn);
   int ground=btr_height(w.seed,w.gen,v.x+dx,v.z+dz)-v.y;
   for(int y=sx_min(ground-1,step-1);y<step;y++)sr_local(blocks,x0,z0,v,turn,x,y,z,SC_DIRT);
   sr_local(blocks,x0,z0,v,turn,x,step,z,sx_paving(v.biome,btr_hash(x,117,z,w.seed)));
   for(int y=step+1;y<=sx_max(step+5,ground+5);y++)sr_local(blocks,x0,z0,v,turn,x,y,z,SC_AIR);
  }
 }
}
static inline void sr_build(uint8_t *blocks,SRWorld w,SVVillage v,int turn,int cx,int cz){
 int x0=cx*SC_CS,z0=cz*SC_CS;
 for(int i=0;i<2;i++){
  int sign,shift;sr_road(v,i,&sign,&shift);
  SRGrade grade;
  if(sr_dry(w,v,turn,i,grade)){sr_apply_dry(blocks,w.world,v,x0,z0,turn,i,grade);continue;}
  int previous=0;
  for(int t=27;t<=SR_LAST;t++){
   int dx=t*sign,dz=shift;sx_rotate(&dx,&dz,turn);
   int natural=btr_height(w.world.seed,w.world.gen,v.x+dx,v.z+dz)-v.y;
   int target=v.biome==BTR_COAST?(t>32?-2:t>30?-1:0):natural;
   int step=t==27?0:sr_clamp(target,previous-1,previous+1);previous=step;
   for(int band=-1;band<=1;band++){
    int x=t*sign,z=shift+band,d=x,e=z;sx_rotate(&d,&e,turn);
    int ground=btr_height(w.world.seed,w.world.gen,v.x+d,v.z+e)-v.y;
    if(v.biome!=BTR_COAST){
     for(int y=sx_min(ground-1,step-1);y<step;y++)sr_local(blocks,x0,z0,v,turn,x,y,z,SC_DIRT);
    }else if(!band&&t%4==0){
     for(int y=ground+1;y<step;y++)sr_local(blocks,x0,z0,v,turn,x,y,z,SC_LOG);
    }
    sr_local(blocks,x0,z0,v,turn,x,step,z,sx_paving(v.biome,btr_hash(x,117,z,w.world.seed)));
    for(int y=step+1;y<=sx_max(step+5,natural+5);y++)
     sr_local(blocks,x0,z0,v,turn,x,y,z,v.biome==BTR_COAST&&y+v.y<=SC_SEA?SC_WATER:SC_AIR);
   }
  }
 }
}
static inline void sr_protect(SRWorld w,BTPos p){
 const int reach=SR_LAST+1;
 if(!w.remember)return;
 for(int z=btr_div(p.z-reach,SV_FRONTIER_GRID);z<=btr_div(p.z+reach,SV_FRONTIER_GRID);z++)
  for(int x=btr_div(p.x-reach,SV_FRONTIER_GRID);x<=btr_div(p.x+reach,SV_FRONTIER_GRID);x++){
   SVVillage v;SRGrade g;
   if(!sv_village_at(w.world,x,z,&v)||v.layout!=SV_CROSSROAD_GEN||v.biome==BTR_COAST)continue;
   int turn=sx_plan(v).turn,a=p.x-v.x,b=p.z-v.z;sx_rotate(&a,&b,(4-turn)%4);
   for(int i=0;i<2;i++){
    int sign,shift;sr_road(v,i,&sign,&shift);
    if(a*sign<SR_FIRST-1||a*sign>reach||sc_abs(b-shift)>2)continue;
    if(sr_dry(w,v,turn,i,g))
     w.remember(w.ctx,btr_div(v.x,SV_FRONTIER_GRID),btr_div(v.z,SV_FRONTIER_GRID),i);
   }
  }
}
#endif
