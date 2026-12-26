/* Go village.go and village_crossroads.go site selection, without building
 * geometry. Save-level migration provides the occupancy/compatibility state. */
#ifndef STRUCTURE_VILLAGES_BROWSER_H
#define STRUCTURE_VILLAGES_BROWSER_H
#include "structure-camps-browser.h"

enum {
 SV_CROSSROAD_GEN = 14, SV_EARLY_GRID = 96, SV_FRONTIER_GRID = 128,
 SV_SURVEY_GRID = 112, SV_SURVEY_RADIUS = 12
};
typedef struct {int x,y,z,biome,legacy,layout;} SVVillage;
typedef struct {
 int preserved;  /* protected generation 12/13 layout, or zero */
 unsigned legacy_layout;  /* bits 7..11 carry exact Go map flags */
 int harbor_veto;
} SVCellState;
typedef int (*SVFrozen)(void *, int, int); /* chunk indices, not block positions */
typedef SVCellState (*SVState)(void *, int, int); /* village cell indices */
typedef struct {
 uint32_t seed;
 int gen;
 void *ctx;
 SVFrozen frozen;
 SVState cell_state;
 const SVVillage *legacy;
 size_t legacy_count;
} SVWorld;

static inline int sv_grid(int gen){ return gen>=7?SV_FRONTIER_GRID:SV_EARLY_GRID; }
static inline int sv_frozen_area(SVWorld w,int x,int z,int r){
 for(int j=btr_div(z-r,SC_CS);j<=btr_div(z+r,SC_CS);j++)
  for(int i=btr_div(x-r,SC_CS);i<=btr_div(x+r,SC_CS);i++)
   if(w.frozen(w.ctx,i,j))return 1;
 return 0;
}

/* Candidate origin independent of generation and village occupancy. Both
 * harbor exclusion and restoration of old observatories call this in Go. */
static inline int sv_near_old_landmark(SVWorld w,int x,int z){
 for(int j=btr_div(z-49,SV_SURVEY_GRID);j<=btr_div(z+49,SV_SURVEY_GRID);j++){
  for(int i=btr_div(x-49,SV_SURVEY_GRID);i<=btr_div(x+49,SV_SURVEY_GRID);i++){
   int a,b,facing;
   if(btr_survey_origin_gen(w.seed,w.gen,i,j,&a,&b,&facing)&&sc_abs(a-x)<49&&sc_abs(b-z)<49&&
      btr_height(w.seed,w.gen,a,b)>=SC_SEA+3)return 1;
  }
 }
 for(int j=btr_div(z-49,SC_CELL);j<=btr_div(z+49,SC_CELL);j++){
  for(int i=btr_div(x-49,SC_CELL);i<=btr_div(x+49,SC_CELL);i++){
   uint32_t h=btr_hash(i,267,j,w.seed+604u);
   unsigned jitter=w.gen==BTR_BALANCED_GEN?24u:54u;int margin=w.gen==BTR_BALANCED_GEN?40:25;
   int a=i*SC_CELL+margin+(int)((h>>8)%jitter),b=j*SC_CELL+margin+(int)((h>>16)%jitter);
   if(h%100<(w.gen==BTR_BALANCED_GEN?34u:45u)&&sc_abs(a-x)<49&&sc_abs(b-z)<49&&btr_height(w.seed,w.gen,a,b)>=SC_SEA+2)return 1;
  }
 }
 return 0;
}
static inline int sv_village_at(SVWorld w,int cx,int cz,SVVillage *out){
 if(w.gen<4||!w.frozen||!w.cell_state)return 0;
 uint32_t h=btr_hash(cx,119,cz,w.seed),rate=w.gen>=7?34u:62u,jitter=w.gen>=7?48u:36u;
 if(w.gen==BTR_BALANCED_GEN){rate=38;jitter=24;}
 if(h%100>=rate)return 0;
 int cell=sv_grid(w.gen),margin=w.gen==BTR_BALANCED_GEN?52:w.gen>=7?40:30,bound=w.gen>=7?35:25;
 int x=cx*cell+margin+(int)((h>>8)%jitter),z=cz*cell+margin+(int)((h>>16)%jitter);
 if(x<-SC_LIMIT+bound||x>=SC_LIMIT-bound||z<-SC_LIMIT+bound||z>=SC_LIMIT-bound)return 0;
 int y=btr_height(w.seed,w.gen,x,z);
 if(w.gen>=SV_CROSSROAD_GEN&&y<SC_SEA){
  if(h%100>=(w.gen==BTR_BALANCED_GEN?6u:5u)||w.cell_state(w.ctx,cx,cz).harbor_veto||sv_frozen_area(w,x,z,34)||
     sv_near_old_landmark(w,x,z))return 0;
  for(int a=-24;a<=24;a+=24)for(int b=-24;b<=24;b+=24){
   int height=btr_height(w.seed,w.gen,x+a,z+b);
   if(height>SC_SEA+2||height<SC_SEA-13)return 0;
  }
  *out=(SVVillage){x,SC_SEA+1,z,BTR_COAST,0,SV_CROSSROAD_GEN};
  return 1;
 }
 if(y<SC_SEA+3||w.frozen(w.ctx,btr_div(x,SC_CS),btr_div(z,SC_CS)))return 0;
 if(w.gen>=7){
  if(sv_frozen_area(w,x,z,34))return 0;
  static const int sides[4][2]={{20,0},{-20,0},{0,20},{0,-20}};
  for(int i=0;i<4;i++){
   int height=btr_height(w.seed,w.gen,x+sides[i][0],z+sides[i][1]);
   if(height<SC_SEA||sc_abs(height-y)>6)return 0;
  }
 }
 SVCellState state=w.cell_state(w.ctx,cx,cz);
 int layout=w.gen==BTR_BALANCED_GEN?SV_CROSSROAD_GEN:w.gen;
 if(w.gen>=SV_CROSSROAD_GEN&&state.preserved)layout=state.preserved;
 for(int g=11;g>=7;g--)
  if(w.gen>=g+1&&(state.legacy_layout&(1u<<g)))layout=g;
 *out=(SVVillage){x,y,z,btr_climate(w.seed,w.gen,x,z),0,layout};
 return 1;
}

/* Visits generated sites in Go order, then saved legacy sites in their saved
 * slice order. A true visitor result ends the search and returns true. */
typedef int (*SVVisitor)(void *,SVVillage);
static inline int sv_visit_villages(SVWorld w,int x,int z,SVVisitor visit,void *ctx){
 int cell=sv_grid(w.gen),cx=btr_div(x,cell),cz=btr_div(z,cell);
 for(int j=cz-1;j<=cz+1;j++) for(int i=cx-1;i<=cx+1;i++){
  SVVillage v;
  if(sv_village_at(w,i,j,&v)&&visit(ctx,v))return 1;
 }
 if(w.gen>=7){
  for(size_t i=0;i<w.legacy_count;i++){
   SVVillage v=w.legacy[i];
   if(sc_abs(v.x-x)<160&&sc_abs(v.z-z)<160&&visit(ctx,v))return 1;
  }
 }
 return 0;
}

typedef struct {int x,z,r,inclusive;} SVNear;
static inline int sv_visit_near(void *ctx,SVVillage v){
 SVNear *nearby=ctx;
 int r=nearby->r-(nearby->inclusive==0);
 return sc_abs(v.x-nearby->x)<=r&&sc_abs(v.z-nearby->z)<=r;
}
static inline int sv_near_village(SVWorld w,int x,int z,int r,int inclusive){
 SVNear nearby={x,z,r,inclusive};
 return sv_visit_villages(w,x,z,sv_visit_near,&nearby);
}

/* State adapter for camp selection. No cache needed for parity, though real
 * gameplay should cache site decisions and invalidate on migration changes. */
static inline int sv_camp_frozen14(void *ctx,int x,int z){
 return sv_frozen_area(*(const SVWorld *)ctx,x,z,14);
}
static inline int sv_camp_village49(void *ctx,int x,int z){
 return sv_near_village(*(const SVWorld *)ctx,x,z,49,0);
}
static inline SCCampWorld sv_camp_world(SVWorld *w){
 return (SCCampWorld){w->seed,w->gen,w,sv_camp_frozen14,sv_camp_village49};
}
#endif
