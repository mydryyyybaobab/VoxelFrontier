/* Current-generation civic sites, gardens, and all eight biome house kits.
 * The painters' data is compiled C generated from the Go authority (no Go or
 * JavaScript is used at runtime). Plans must come from sx_plan. */
#ifndef STRUCTURE_CROSSROADS_SITES_H
#define STRUCTURE_CROSSROADS_SITES_H
#include "structure-crossroads-browser.h"

enum {
 SS_BIRCH_LOG=20,SS_ACACIA_LOG=22,SS_CHERRY_LOG=24,
 SS_WHEAT=30,SS_CARROT=33,SS_POTATO=34,
 SS_DOOR_X=46,SS_DOOR_Z=47,SS_DOOR_OPEN_X=48,SS_DOOR_TOP_X=50,SS_DOOR_TOP_OPEN_X=52
};
typedef struct {int8_t x,y,z;uint8_t len,block;} SXSiteSpan;
typedef struct {const SXSiteSpan *runs;size_t n;} SXSiteTable;
#include "structure-crossroads-sites-tables.h"

static inline void ss_table(uint8_t *blocks,int x0,int z0,SVVillage v,
                           int dx,int dz,int turn,SXSiteTable table,int turn_doors){
 for(size_t i=0;i<table.n;i++){
  SXSiteSpan s=table.runs[i];unsigned block=s.block;
  if(turn_doors&&turn%2!=0&&(block==SS_DOOR_X||block==SS_DOOR_OPEN_X||
      block==SS_DOOR_TOP_X||block==SS_DOOR_TOP_OPEN_X))block++;
  for(int j=0;j<s.len;j++){
   int x=s.x+j,z=s.z;sx_rotate(&x,&z,turn);
   sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},x+dx,s.y,z+dz,block);
  }
 }
}
static inline unsigned ss_beam(int bio){
 switch(bio){
 case BTR_ACACIA:return SS_ACACIA_LOG;
 case BTR_BIRCH:return SS_BIRCH_LOG;
 case BTR_CHERRY:return SS_CHERRY_LOG;
 default:return SC_LOG;
 }
}
static inline void ss_local(uint8_t *blocks,int x0,int z0,SVVillage v,int turn,int x,int y,int z,unsigned block){
 sx_rotate(&x,&z,turn);
 sc_put(blocks,x0,z0,(SCCamp){v.x,v.y,v.z,0},x,y,z,block);
}
static inline void ss_garden(uint8_t *blocks,int x0,int z0,SVVillage v,int turn,SXRect a,unsigned vegetable){
 if(v.biome==BTR_COAST){
  for(int x=a.x1;x<=a.x2;x++)for(int z=a.z1;z<=a.z2;z++)
   ss_local(blocks,x0,z0,v,turn,x,-1,z,SC_PLANKS);
 }
 unsigned beam=ss_beam(v.biome);
 int mid=(a.x1+a.x2)/2;
 for(int z=a.z1;z<=a.z2;z++)for(int x=a.x1;x<=a.x2;x++){
  if(x==a.x1||x==a.x2||z==a.z1||z==a.z2)ss_local(blocks,x0,z0,v,turn,x,0,z,beam);
  else if(x==mid)ss_local(blocks,x0,z0,v,turn,x,0,z,SC_WATER);
  else{
   ss_local(blocks,x0,z0,v,turn,x,0,z,SC_DIRT);
   ss_local(blocks,x0,z0,v,turn,x,1,z,x>mid?vegetable:SS_WHEAT);
  }
 }
 ss_local(blocks,x0,z0,v,turn,a.x1,1,a.z1,beam);
 ss_local(blocks,x0,z0,v,turn,a.x1,2,a.z1,SC_TORCH);
 ss_local(blocks,x0,z0,v,turn,a.x2,1,a.z2,beam);
 ss_local(blocks,x0,z0,v,turn,a.x2,2,a.z2,SC_TORCH);
}
static inline int ss_near_chunk(int x,int z,int x0,int z0,int margin){
 return x+margin>=x0&&x-margin<x0+SC_CS&&z+margin>=z0&&z-margin<z0+SC_CS;
}
static inline void ss_build_sites(uint8_t *blocks,SVVillage v,const SXPlan *p,int cx,int cz){
 if(v.biome<BTR_MEADOW||v.biome>BTR_COAST||v.layout<SV_CROSSROAD_GEN)return;
 int x0=cx*SC_CS,z0=cz*SC_CS,idx=v.biome-1;
 if(ss_near_chunk(v.x,v.z,x0,z0,22))
  ss_table(blocks,x0,z0,v,0,0,p->turn,sx_civic_tables[idx],0);
 for(int i=0;i<2;i++)
  ss_garden(blocks,x0,z0,v,p->turn,p->fields[i],i?SS_POTATO:SS_CARROT);
 for(size_t i=0;i<p->house_count;i++){
  SXHouse h=p->houses[i];
  if(h.kind<SX_SMITH||h.kind>SX_STORE||!ss_near_chunk(v.x+h.x,v.z+h.z,x0,z0,10))continue;
  ss_table(blocks,x0,z0,v,h.x,h.z,h.facing,sx_home_tables[idx][h.kind-1],1);
 }
}
#endif
