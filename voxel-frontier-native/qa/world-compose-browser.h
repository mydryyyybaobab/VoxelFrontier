/* Composed Go-authoritative terrain passes. Qualification only: no runtime
 * call sites until old village generation and save migration exist. */
#ifndef VF_WORLD_COMPOSE_BROWSER_H
#define VF_WORLD_COMPOSE_BROWSER_H
#include "cave-weave-browser.h"
#include "legacy-survey-browser.h"
#include "legacy-depths-browser.h"
#include "structure-crossroads-sites.h"
#include "structure-crossroads-ramps.h"
#include "structure-legacy-browser.h"

typedef int (*BPReadFrozen)(void *ctx,int cx,int cz,uint8_t out[16384]);
typedef void (*BPWriteChunk)(void *ctx,int cx,int cz,uint8_t out[16384]);
typedef struct {
 SVWorld villages;
 int spruce_species,woven_caves,caves_legacy,depths_legacy;
 int skip_villages; /* test the otherwise unchanged reference prefix */
 LSQuery station_veto,station_legacy;
 BPReadFrozen frozen_chunk;
 BPWriteChunk edit_overlay;
 SRVeto ramp_veto;
} BPWorld;
enum { BP_OUTSIDE=0,BP_GENERATED=1,BP_FROZEN=2,BP_NEEDS_LEGACY=3 };
static inline int bp_unmarked(void *ctx,int x,int z){
 (void)ctx;(void)x;(void)z;return 0;
}
static inline SVCellState bp_default_village(void *ctx,int x,int z){
 (void)ctx;(void)x;(void)z;return (SVCellState){0};
}
static inline int bp_station_blocked(void *ctx,int x,int z){
 BPWorld *w=ctx;SVWorld v=w->villages;
 if(sv_frozen_area(v,x,z,12)||sv_near_village(v,x,z,49,0))return 1;
 SCCamp c[9];int n=sc_camps_around(sv_camp_world(&w->villages),x,z,c);
 for(int i=0;i<n;i++){
  int dx=x-c[i].x,dz=z-c[i].z;
  if(dx*dx+dz*dz<29*29)return 1;
 }
 return 0;
}
static inline int bp_station_veto(void *ctx,int x,int z){
 const BPWorld *w=ctx;return w->station_veto&&w->station_veto(w->villages.ctx,x,z);
}
static inline int bp_station_legacy(void *ctx,int x,int z){
 const BPWorld *w=ctx;return w->station_legacy&&w->station_legacy(w->villages.ctx,x,z);
}
static inline LSWorld bp_stations(BPWorld *w){
 return (LSWorld){w->villages.seed,w->villages.gen,w,bp_station_veto,bp_station_blocked,bp_station_legacy};
}
static inline int bp_protected(BPWorld *w,int x,int z,int frozen,int village,int camp,int station){
 SVWorld v=w->villages;LSWorld s=bp_stations(w);
 return sv_frozen_area(v,x,z,frozen)||sv_near_village(v,x,z,village,1)||
  sc_camp_within(sv_camp_world(&w->villages),x,z,camp)||ls_station_within(&s,x,z,station);
}
static inline int bp_woven_mouth(void *ctx,int x,int z){BPWorld *w=ctx;return (w->villages.gen==BTR_BALANCED_GEN&&abs(x)<36&&abs(z)<36)||bp_protected(ctx,x,z,28,64,41,48); }
static inline int bp_expanded_site(void *ctx,int x,int z){BPWorld *w=ctx;return (w->villages.gen==BTR_BALANCED_GEN&&abs(x)<36&&abs(z)<36)||bp_protected(ctx,x,z,38,75,52,59); }
static inline int bp_default_ramp(void *ctx,int x,int z,int side){
 (void)side;return bp_unmarked(ctx,x,z);
}
typedef struct {BPWorld *w;int cx,cz;uint8_t *out;} BPVillageChunk;
static inline int bp_village(void *ctx,SVVillage site){
 BPVillageChunk *c=ctx;BPWorld *w=c->w;
 if(!sl_visit_legacy_site(c->out,w->villages,site,c->cx,c->cz))return 0;
 SXPlan plan=sx_plan(site);
 sx_land_and_roads(c->out,w->villages,site,&plan,c->cx,c->cz);
 ss_build_sites(c->out,site,&plan,c->cx,c->cz);
 SRWorld r={.world=w->villages,.ctx=w->villages.ctx,.veto=w->ramp_veto?w->ramp_veto:bp_default_ramp};
 sr_build(c->out,r,site,plan.turn,c->cx,c->cz);
 return 0;
}
static inline int bp_overworld(BPWorld *w,int cx,int cz,uint8_t out[16384]){
 if(cx< -128||cx>=128||cz< -128||cz>=128)return BP_OUTSIDE;
 SVWorld v=w->villages;
 if(!v.frozen||!v.cell_state)return BP_OUTSIDE;
 if(v.frozen(v.ctx,cx,cz))return w->frozen_chunk&&w->frozen_chunk(v.ctx,cx,cz,out)?BP_FROZEN:BP_OUTSIDE;
 btr_base_chunk(v.seed,v.gen,cx,cz,out);
 btr_trees(v.seed,v.gen,w->spruce_species,cx,cz,out);
 if(w->woven_caves&&!w->caves_legacy&&v.gen>=SV_CROSSROAD_GEN){
  BWWorld bw={v.seed,v.gen,bp_woven_mouth,w};
  bw_carve(&bw,cx,cz,out);
 }
 LCWorld lc={v.seed,v.gen,w->caves_legacy,bp_expanded_site,w};
 lc_overlay(&lc,cx,cz,out);
 if(!w->skip_villages&&sv_visit_villages(v,cx*16+8,cz*16+8,bp_village,&(BPVillageChunk){w,cx,cz,out}))
  return BP_NEEDS_LEGACY;
 sc_build_camps(sv_camp_world(&w->villages),cx,cz,out);
 LSWorld s=bp_stations(w);ls_overlay(&s,cx,cz,out);
 if(w->edit_overlay)w->edit_overlay(v.ctx,cx,cz,out);
 return BP_GENERATED;
}
static inline int bp_chunk(BPWorld *w,int cx,int cz,uint8_t out[16384]){
 LDWorld d={w->villages.seed,w->depths_legacy};
 if(!ld_valid_chunk(d,cx,cz))return bp_overworld(w,cx,cz,out);
 SVWorld v=w->villages;
 if(!v.frozen)return BP_OUTSIDE;
 if(v.frozen(v.ctx,cx,cz))return w->frozen_chunk&&w->frozen_chunk(v.ctx,cx,cz,out)?BP_FROZEN:BP_OUTSIDE;
 if(!ld_chunk(d,cx,cz,out))return BP_OUTSIDE;
 if(w->edit_overlay){
  uint8_t edits[16384];memcpy(edits,out,sizeof(edits));
  w->edit_overlay(v.ctx,cx,cz,edits);
  for(int y=1;y<64;y++)for(int z=0;z<16;z++)for(int x=0;x<16;x++)
   if(!ld_locked(d,cx*16+x,y,cz*16+z))out[btr_index(x,y,z)]=edits[btr_index(x,y,z)];
 }
 return BP_GENERATED;
}
#endif
