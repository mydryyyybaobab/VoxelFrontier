/* Exact current-generation crossroad plan plus the village's first terrain
 * overlay (grading / timber platforms and road paving). This is a staging
 * layer, not a complete village block generator yet. */
#ifndef STRUCTURE_CROSSROADS_BROWSER_H
#define STRUCTURE_CROSSROADS_BROWSER_H
#include "structure-villages-browser.h"

enum {SX_SMITH=1,SX_COTTAGE,SX_HALL,SX_BARN,SX_INN,SX_BAKERY,SX_STORE};
enum {SX_ADOBE=26,SX_MAX_ROADS=23,SX_HOUSES=8,SX_MAX_ZONES=SX_MAX_ROADS+SX_HOUSES+2};
typedef struct {int x1,z1,x2,z2;} SXRect;
typedef struct {int x,z,w,d,h,facing,kind;} SXHouse;
typedef struct {int left_shift,right_shift,left_fork,right_fork,deep,width,common;} SXGrammar;
typedef struct {
 int turn;
 size_t house_count,road_count;
 SXHouse houses[SX_HOUSES];
 SXRect roads[SX_MAX_ROADS],fields[2];
} SXPlan;
static inline int sx_min(int a,int b){return a<b?a:b;}
static inline int sx_max(int a,int b){return a>b?a:b;}
static inline void sx_rotate(int *x,int *z,int f){
 int a=*x,b=*z;
 if(f==1){*x=-b;*z=a;}
 else if(f==2){*x=-a;*z=-b;}
 else if(f==3){*x=b;*z=-a;}
}
static inline SXRect sx_sorted(int x,int z,int a,int b){
 return (SXRect){sx_min(x,a),sx_min(z,b),sx_max(x,a),sx_max(z,b)};
}
static inline SXRect sx_turned(SXRect r,int t){
 sx_rotate(&r.x1,&r.z1,t);sx_rotate(&r.x2,&r.z2,t);
 return sx_sorted(r.x1,r.z1,r.x2,r.z2);
}
static inline SXGrammar sx_grammar(int bio){
 switch(bio){
 case BTR_DESERT:return (SXGrammar){0,2,-1,-1,20,1,14};
 case BTR_ACACIA:return (SXGrammar){-2,2,1,-1,20,1,-12};
 case BTR_FOREST:return (SXGrammar){-2,-1,-1,1,18,1,12};
 case BTR_BIRCH:return (SXGrammar){2,-2,1,1,20,1,-17};
 case BTR_CHERRY:return (SXGrammar){1,-2,-1,-1,19,1,15};
 case BTR_SNOW:return (SXGrammar){0,0,1,-1,18,1,12};
 case BTR_COAST:return (SXGrammar){0,0,1,1,19,1,-19};
 default:return (SXGrammar){-1,1,-1,1,19,1,11};
 }
}
static inline void sx_road(SXPlan *p,SXRect a){p->roads[p->road_count++]=sx_turned(a,p->turn);}
static inline void sx_house(SXPlan *p,int x,int z,int face,int index,uint32_t seed){
 static const int roles[]={SX_SMITH,SX_COTTAGE,SX_HALL,SX_BARN,SX_INN,SX_BAKERY,SX_COTTAGE,SX_STORE};
 int k=roles[(index+(int)(seed%8))%8];
 int w=3,d=3,h=3;
 if(k==SX_HALL){w=4;h=5;}
 else if(k==SX_BARN||k==SX_INN){w=4;d=4;h=4;}
 else if(k==SX_SMITH||k==SX_STORE)w=4;
 else if(k==SX_BAKERY)d=4;
 sx_rotate(&x,&z,p->turn);
 p->houses[p->house_count++]=(SXHouse){x,z,w,d,h,(face+p->turn)%4,k};
}
static inline void sx_field_gate(SXRect a,int *x,int *z){
 *z=(a.z1+a.z2)/2;
 *x=a.x1<0?a.x2+1:a.x1-1;
}
static inline SXPlan sx_plan(SVVillage v){
 uint32_t seed=btr_hash(v.x,117,v.z,812u);
 SXGrammar c=sx_grammar(v.biome);
 SXPlan p={.turn=(int)((seed>>8)&3)};
 sx_road(&p,(SXRect){-5,-5,5,4});
 int common=c.common;
 sx_road(&p,sx_sorted(-1,0,1,common));
 sx_road(&p,sx_sorted(-2,common-1,2,common+1));
 if(v.biome==BTR_BIRCH||v.biome==BTR_DESERT)sx_road(&p,sx_sorted(-1,-common/2,1,0));
 else if(v.biome==BTR_SNOW)sx_road(&p,sx_sorted(-1,common,1,-common));
 else if(v.biome==BTR_CHERRY)sx_road(&p,sx_sorted(0,common,3,common+1));
 for(int i=0;i<2;i++){
  int sign=i?1:-1,shift=i?c.right_shift:c.left_shift,n=i?c.right_fork:c.left_fork;
  int deep=c.deep+(int)((seed>>(13+2*i))&1);
  int start=4*sign,end=27*sign,r=c.width,side=15*sign;
  sx_road(&p,sx_sorted(start,shift-r,end,shift+r));
  sx_road(&p,sx_sorted(start-r,sx_min(0,shift)-1,start+r,sx_max(0,shift)+1));
  sx_road(&p,sx_sorted(side-1,shift,side+1,shift+n*(deep+3)));
  for(int j=0;j<3;j++){
   int row=j==0?-1:j==1?1:n;
   int set=j==2?9:8+(int)((seed>>(15+2*j+i))&1);
   int x=(j==2?8:22)*sign,z=shift+row*set;
   sx_house(&p,x,z,row<0?0:2,4*i+j,seed);
   int threshold=z-row*p.houses[p.house_count-1].d;
   sx_road(&p,sx_sorted(x-1,sx_min(shift,threshold),x+1,sx_max(shift,threshold)));
  }
  int rear_x=8*sign,rear_z=shift+n*deep;
  sx_house(&p,rear_x,rear_z,sign<0?1:3,4*i+3,seed);
  sx_road(&p,sx_sorted(rear_x+sign*p.houses[p.house_count-1].d,rear_z-1,side,rear_z+1));
  SXRect a=sx_sorted(18*sign,shift+n*(deep-3),25*sign,shift+n*(deep+4));
  p.fields[i]=a;
  int gx,gz;sx_field_gate(a,&gx,&gz);
  sx_road(&p,sx_sorted(gx,gz-1,side,gz+1));
 }
 return p;
}
static inline SXRect sx_houserect(SXHouse h){
 int x=-h.w-1,z=-h.d-1,a=h.w+1,b=h.d+3;
 sx_rotate(&x,&z,h.facing);sx_rotate(&a,&b,h.facing);
 return sx_sorted(x+h.x,z+h.z,a+h.x,b+h.z);
}
static inline size_t sx_destinations(SVVillage v,const SXPlan *p,BTPos out[SX_HOUSES+4]){
 size_t count=0;
 out[count++]=(BTPos){v.x-3,v.y+1,v.z};out[count++]=(BTPos){v.x+3,v.y+1,v.z};
 for(size_t i=0;i<p->house_count;i++){
  SXHouse h=p->houses[i];int x=0,z=h.d+2;
  sx_rotate(&x,&z,h.facing);
  out[count++]=(BTPos){v.x+h.x+x,v.y+1,v.z+h.z+z};
 }
 for(int i=0;i<2;i++){
  int x,z;sx_field_gate(p->fields[i],&x,&z);sx_rotate(&x,&z,p->turn);
  out[count++]=(BTPos){v.x+x,v.y+1,v.z+z};
 }
 return count;
}
static inline int sx_rect_distance(SXRect a,int x,int z){
 int dx=sx_max(0,sx_max(a.x1-x,x-a.x2)),dz=sx_max(0,sx_max(a.z1-z,z-a.z2));
 return sx_max(dx,dz);
}
static inline void sx_grade(uint8_t *blocks,SVWorld w,SVVillage v,int x0,int z0,const SXRect *zones,size_t n){
 for(int lz=0;lz<SC_CS;lz++)for(int lx=0;lx<SC_CS;lx++){
  int x=x0+lx,z=z0+lz,dx=x-v.x,dz=z-v.z,distance=99;
  for(size_t i=0;i<n;i++)distance=sx_min(distance,sx_rect_distance(zones[i],dx,dz));
  if(distance>3)continue;
  int natural=btr_height(w.seed,w.gen,x,z),h=v.y;
  if(distance>0)h=(int)round(v.y+(double)(natural-v.y)*distance/4);
  int surface=v.biome==BTR_DESERT?SC_SAND:v.biome==BTR_SNOW?SC_SNOW:SC_GRASS;
  for(int y=sx_max(1,sx_min(natural,h)-2);y<SC_HEIGHT;y++){
   int b=y<h-2?SC_STONE:y<h?SC_DIRT:y==h?surface:SC_AIR;
   blocks[btr_index(lx,y,lz)]=(uint8_t)b;
  }
 }
}
static inline unsigned sx_paving(int bio,uint32_t detail){
 switch(bio){
 case BTR_COAST:return SC_PLANKS;
 case BTR_SNOW:return detail%7==0?SC_SNOW:SC_COBBLE;
 case BTR_DESERT:return detail%6==0?SC_SAND:SX_ADOBE;
 case BTR_FOREST:return detail%9==0?SC_COBBLE:SC_DIRT;
 case BTR_BIRCH:return detail%5==0?SC_LOG:SC_DIRT;
 case BTR_ACACIA:return detail%7==0?SX_ADOBE:SC_DIRT;
 case BTR_CHERRY:return detail%4==0?SX_ADOBE:SC_COBBLE;
 default:return detail%5==0?SC_COBBLE:SC_DIRT;
 }
}
static inline void sx_land_and_roads(uint8_t *blocks,SVWorld w,SVVillage v,const SXPlan *p,int cx,int cz){
 int x0=cx*SC_CS,z0=cz*SC_CS;
 SXRect zones[SX_MAX_ZONES];
 size_t n=p->road_count;
 memcpy(zones,p->roads,n*sizeof(*zones));
 for(size_t i=0;i<p->house_count;i++)zones[n++]=sx_houserect(p->houses[i]);
 for(size_t i=0;i<2;i++)zones[n++]=sx_turned(p->fields[i],p->turn);
 if(v.biome!=BTR_COAST)sx_grade(blocks,w,v,x0,z0,zones,n);
 else{
  for(int lz=0;lz<SC_CS;lz++)for(int lx=0;lx<SC_CS;lx++){
   int x=x0+lx,z=z0+lz,dx=x-v.x,dz=z-v.z,deck=0;
   for(size_t i=0;i<n;i++)if(!sx_rect_distance(zones[i],dx,dz)){deck=1;break;}
   if(!deck)continue;
   int floor=btr_height(w.seed,w.gen,x,z);
   for(int y=1;y<=sx_max(12,floor-v.y+6);y++)
    sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},dx,y,dz,SC_AIR);
   sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},dx,0,dz,SC_PLANKS);
   if(dx%4==0&&dz%4==0)for(int y=floor+1;y<v.y;y++)
    sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},dx,y-v.y,dz,SC_LOG);
  }
 }
 for(size_t i=0;i<p->road_count;i++){
  SXRect a=p->roads[i];
  for(int z=a.z1;z<=a.z2;z++)for(int x=a.x1;x<=a.x2;x++)
   sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},x,0,z,sx_paving(v.biome,btr_hash(v.x+x,551,v.z+z,w.seed)));
 }
}
#endif
