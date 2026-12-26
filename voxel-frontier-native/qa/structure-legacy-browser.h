/* Historical Go village overlay, for generation 4–13 and retained older
 * sites living in later saves. Calls are ordered as in buildVillages. */
#ifndef STRUCTURE_LEGACY_BROWSER_H
#define STRUCTURE_LEGACY_BROWSER_H
#include "structure-legacy-plans.h"
#include "structure-crossroads-sites.h"

enum {SL_ROOF=27,SL_GLASS=28,SL_MAX_ZONES=SX_MAX_ZONES+2};
typedef struct {int kind,w,d,h;SXSiteTable table;} SLHomeTable;
typedef struct {const SLHomeTable *keys;size_t n;} SLHomeList;
#include "structure-legacy-tables.h"

static inline int sl_group(int layout){return layout>=12?3:layout==11?2:layout>=9?1:0;}
static inline unsigned sl_surface(int bio){
 return bio==BTR_DESERT?SC_SAND:bio==BTR_SNOW?SC_SNOW:SC_GRASS;
}
static inline void sl_column(uint8_t *blocks,int x,int y,int z,unsigned id){
 if((unsigned)y<SC_HEIGHT)blocks[btr_index(x,y,z)]=(uint8_t)id;
}
static inline void sl_early(uint8_t *blocks,SVWorld w,SVVillage v,int cx,int cz){
 unsigned wall=SC_PLANKS,roof=SL_ROOF,surface=sl_surface(v.biome);
 if(v.biome==BTR_DESERT)wall=SX_ADOBE;
 else if(v.biome==BTR_SNOW){wall=SC_LOG;roof=SC_SNOW;}
 else if(v.biome==BTR_ACACIA)wall=SS_ACACIA_LOG;
 else if(v.biome==BTR_BIRCH)wall=SS_BIRCH_LOG;
 else if(v.biome==BTR_CHERRY)wall=SS_CHERRY_LOG;
 int x0=cx*SC_CS,z0=cz*SC_CS;
 for(int z=0;z<SC_CS;z++)for(int x=0;x<SC_CS;x++){
  int dx=x+x0-v.x,dz=z+z0-v.z,y=v.y;
  if(dx*dx+dz*dz>400)continue;
  for(int a=1;a<SC_HEIGHT;a++)sl_column(blocks,x,a,z,a<y-2?SC_STONE:a<y?SC_DIRT:a==y?surface:SC_AIR);
  if(sc_abs(dx)<=2||sc_abs(dz)<=2)sl_column(blocks,x,y,z,SC_COBBLE);
  for(int hx=-10;hx<=10;hx+=20)for(int hz=-10;hz<=10;hz+=20){
   int ax=dx-hx,az=dz-hz;
   if(sc_abs(ax)>4||sc_abs(az)>4)continue;
   sl_column(blocks,x,y,z,SC_COBBLE);
   if(sc_abs(ax)==4||sc_abs(az)==4)for(int a=1;a<=3;a++){
    unsigned b=wall;
    if(a==2&&(!ax||!az))b=SL_GLASS;
    if(az==-4&&!ax&&a<=2)b=SC_AIR;
    sl_column(blocks,x,y+a,z,b);
   }
   if(w.gen>=5&&ax==2&&az==2)sl_column(blocks,x,y+1,z,SC_CHEST);
   for(int a=0;a<=3;a++)if(sc_abs(ax)<=4-a)sl_column(blocks,x,y+4+a,z,roof);
  }
  if(w.gen>=5){
   if(sc_abs(dx)<=2&&sc_abs(dz)<=2){
    sl_column(blocks,x,y+1,z,sc_abs(dx)==2||sc_abs(dz)==2?SC_COBBLE:SC_WATER);
    if(sc_abs(dx)==2&&sc_abs(dz)==2)for(int a=2;a<=4;a++)sl_column(blocks,x,y+a,z,wall);
    sl_column(blocks,x,y+5,z,roof);
   }
   if(sc_abs(dx)>=15&&sc_abs(dx)<=18&&sc_abs(dz)<=2){
    sl_column(blocks,x,y,z,SC_COBBLE);
    if((sc_abs(dx)==15||sc_abs(dx)==18)&&sc_abs(dz)==2)
     for(int a=1;a<=3;a++)sl_column(blocks,x,y+a,z,SC_LOG);
    sl_column(blocks,x,y+4,z,roof);
   }
  }
  if(dx>=-5&&dx<=-3&&dz>=5&&dz<=9){
   sl_column(blocks,x,y,z,SC_DIRT);sl_column(blocks,x,y+1,z,SS_WHEAT);
  }
  if(w.gen>=5&&dx>=3&&dx<=5&&dz>=5&&dz<=9){
   sl_column(blocks,x,y,z,SC_DIRT);sl_column(blocks,x,y+1,z,SS_CARROT);
  }
  if(w.gen>=5&&dx>=3&&dx<=5&&dz>=-9&&dz<=-5){
   sl_column(blocks,x,y,z,SC_DIRT);sl_column(blocks,x,y+1,z,SS_POTATO);
  }
  if(dx==-6&&dz>=5&&dz<=9)sl_column(blocks,x,y,z,SC_WATER);
 }
}
static inline void sl_gen6(uint8_t *blocks,SVWorld w,SVVillage v,int cx,int cz){
 int x0=cx*SC_CS,z0=cz*SC_CS;
 unsigned surface=sl_surface(v.biome);
 for(int z=0;z<SC_CS;z++)for(int x=0;x<SC_CS;x++){
  int ax=x+x0,az=z+z0,edge=sx_max(sc_abs(ax-v.x),sc_abs(az-v.z));
  if(edge>29)continue;
  int h=v.y;
  if(edge>25){
   double blend=(edge-25)/4.;
   h=(int)round((double)v.y*(1-blend)+(double)btr_height(w.seed,w.gen,ax,az)*blend);
  }
  for(int a=1;a<SC_HEIGHT;a++)sl_column(blocks,x,a,z,a<h-3?SC_STONE:a<h?SC_DIRT:a==h?surface:SC_AIR);
 }
 ss_table(blocks,x0,z0,v,0,0,0,sl_gen6_tables[v.biome-1],0);
}
static inline void sl_gen7(uint8_t *blocks,SVWorld w,SVVillage v,int cx,int cz){
 int x0=cx*SC_CS,z0=cz*SC_CS;
 SXPlan p=sl_frontier7_plan(v);SXRect zones[SL_MAX_ZONES];size_t n=p.road_count;
 memcpy(zones,p.roads,n*sizeof zones[0]);
 for(int j=0;j<2;j++)zones[n++]=p.fields[j];
 for(size_t j=0;j<p.house_count;j++)zones[n++]=sx_houserect(p.houses[j]);
 zones[n++]=(SXRect){-9,-6,-5,-2};zones[n++]=(SXRect){5,-6,9,-2};
 sx_grade(blocks,w,v,x0,z0,zones,n);
 ss_table(blocks,x0,z0,v,0,0,0,sl_gen7_tables[v.biome-1][btr_hash(v.x,117,v.z,812)%2],0);
}
static inline unsigned sl_paving(SVWorld w,SVVillage v,int x,int z){
 if(v.layout>=12){
  if(!x&&!z)return SC_COBBLE;
  int ax=sc_abs(x),az=sc_abs(z);
  if(ax<=6&&az<=6&&(ax==6||az==6||ax==az))return SX_ADOBE;
  if(v.biome==BTR_DESERT&&(ax+az)%3!=0)return SX_ADOBE;
  return SC_COBBLE;
 }
 if(x*x+z*z<=18||btr_hash(v.x+x,109,v.z+z,w.seed)%7==0)return SC_COBBLE;
 return v.biome==BTR_DESERT?SX_ADOBE:SC_DIRT;
}
static inline void sl_square(uint8_t *blocks,SVWorld w,SVVillage v,int cx,int cz){
 int x0=cx*SC_CS,z0=cz*SC_CS,bio=v.biome-1,group=sl_group(v.layout);
 SXPlan p=sl_plan(v);SXRect zones[SL_MAX_ZONES];size_t n=p.road_count;
 memcpy(zones,p.roads,n*sizeof zones[0]);
 for(size_t j=0;j<p.house_count;j++)zones[n++]=sx_houserect(p.houses[j]);
 for(int j=0;j<2;j++)zones[n++]=sx_turned(p.fields[j],p.turn);
 zones[n++]=sx_turned((SXRect){3,-5,7,-3},p.turn);
 zones[n++]=sx_turned((SXRect){-7,3,-3,5},p.turn);
 sx_grade(blocks,w,v,x0,z0,zones,n);
 SCCamp base={v.x,v.y,v.z,0};
 for(size_t i=0;i<p.road_count;i++){
  SXRect r=p.roads[i];
  for(int z=r.z1;z<=r.z2;z++)for(int x=r.x1;x<=r.x2;x++)
   sc_put(blocks,x0,z0,base,x,0,z,sl_paving(w,v,x,z));
 }
 ss_table(blocks,x0,z0,v,0,0,p.turn,sl_city_tables[bio][group],0);
 /* Historical geometry never had an ocean deck under the garden. */
 SVVillage garden_v=v;if(garden_v.biome==BTR_COAST)garden_v.biome=BTR_MEADOW;
 for(int j=0;j<2;j++)ss_garden(blocks,x0,z0,garden_v,p.turn,p.fields[j],j?SS_POTATO:SS_CARROT);
 SLHomeList list=sl_home_lists[bio][group];
 for(size_t i=0;i<p.house_count;i++){
  SXHouse h=p.houses[i];
  if(!ss_near_chunk(v.x+h.x,v.z+h.z,x0,z0,10))continue;
  for(size_t j=0;j<list.n;j++){
   const SLHomeTable *q=&list.keys[j];
   if(q->kind==h.kind&&q->w==h.w&&q->d==h.d&&q->h==h.h){
    ss_table(blocks,x0,z0,v,h.x,h.z,h.facing,q->table,1);break;
   }
  }
 }
}
/* Return 0 for a recognized legacy site (including non-intersecting ones).
 * Return 1 only when the site is modern and must use the Crossroads overlay. */
static inline int sl_visit_legacy_site(uint8_t *blocks,SVWorld w,SVVillage v,int cx,int cz){
 if(w.gen<4)return 0;
 int dx=sc_abs(v.x-cx*SC_CS-8),dz=sc_abs(v.z-cz*SC_CS-8);
 if(v.biome<BTR_MEADOW||v.biome>BTR_COAST)return 0;
 if(w.gen>=7){
  if(v.legacy||dx>42||dz>42)return 0;
  if(v.layout>=SV_CROSSROAD_GEN)return 1;
  if(v.layout>=8)sl_square(blocks,w,v,cx,cz);
  else sl_gen7(blocks,w,v,cx,cz);
 }else if(w.gen>=6){
  if(dx<=38&&dz<=38)sl_gen6(blocks,w,v,cx,cz);
 }else if(dx<=32&&dz<=32)sl_early(blocks,w,v,cx,cz);
 return 0;
}
#endif
