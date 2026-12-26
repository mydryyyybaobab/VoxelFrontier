/* Exact survey station selection and grading/voxel overlay from Go. Authored
 * block data is exported locally from the Go builders; no Go at C runtime. */
#ifndef VF_LEGACY_SURVEY_BROWSER_H
#define VF_LEGACY_SURVEY_BROWSER_H
#include "legacy-caves-browser.h"  /* base terrain and rotation */
enum { LS_GRID=112,LS_RADIUS=12,LS_GEN=13 };
typedef struct {int x,y,z,facing;} LSStation;
typedef int (*LSQuery)(void *ctx,int x,int z);
typedef struct {
 uint32_t seed;int gen;void *ctx;
 LSQuery veto_cell; /* (cx,cz) in 112-block survey cells: migration veto map */
 LSQuery blocked_world; /* (x,z) in blocks: Go frozen(12) or village(<49) or camp(hypot<29) */
 LSQuery legacy_cell; /* (cx,cz) in 112-block survey cells: old station geometry map */
} LSWorld;
typedef struct {int8_t x,y,z;uint8_t block;} LSWrite;
#include "legacy-survey-geometry.h"

static inline int ls_origin(uint32_t seed,int cx,int cz,LSStation *station){
 uint32_t h=btr_hash(cx,516,cz,seed+139u);
 if(h%100>=56)return 0;
 int x=cx*LS_GRID+22+(int)((h>>8)%68),z=cz*LS_GRID+22+(int)((h>>16)%68);
 if(x< -2048+LS_RADIUS||x>=2048-LS_RADIUS||z< -2048+LS_RADIUS||z>=2048-LS_RADIUS)return 0;
 *station=(LSStation){x,0,z,(int)(h>>24&3)};return 1;
}
static inline int ls_station_at(const LSWorld *w,int cx,int cz,LSStation *out){
 if(w->gen<LS_GEN||!w->veto_cell||!w->blocked_world||w->veto_cell(w->ctx,cx,cz))return 0;
 LSStation s;
 if(w->gen==BTR_BALANCED_GEN){
  int x,z,facing;if(!btr_survey_origin_gen(w->seed,w->gen,cx,cz,&x,&z,&facing))return 0;
  s=(LSStation){x,0,z,facing};
 }else if(!ls_origin(w->seed,cx,cz,&s))return 0;
 s.y=btr_height(w->seed,w->gen,s.x,s.z);
 if(s.y<23||s.y+11>=64)return 0;
 for(int z=-8;z<=8;z+=8)for(int x=-8;x<=8;x+=8){
  int h=btr_height(w->seed,w->gen,s.x+x,s.z+z);
  if(h<21||abs(h-s.y)>5)return 0;
 }
 if(w->blocked_world(w->ctx,s.x,s.z))return 0;
 *out=s;return 1;
}
static inline int ls_stations_around(const LSWorld *w,int x,int z,LSStation out[9]){
 int cx=btr_div(x,LS_GRID),cz=btr_div(z,LS_GRID),n=0;
 for(int j=cz-1;j<=cz+1;j++)for(int i=cx-1;i<=cx+1;i++)
  if(ls_station_at(w,i,j,&out[n]))n++;
 return n;
}
static inline int ls_station_within(const LSWorld *w,int x,int z,int radius){
 LSStation ss[9];int n=ls_stations_around(w,x,z,ss);
 for(int i=0;i<n;i++)if(abs(ss[i].x-x)<=radius&&abs(ss[i].z-z)<=radius)return 1;
 return 0;
}
static inline BTPos ls_worldpos(LSStation s,int x,int y,int z){
 BTPos p=lc_rotate(x,z,s.facing);p.x+=s.x;p.y=y+s.y;p.z+=s.z;return p;
}
static inline BTPos ls_chest(LSStation s){return ls_worldpos(s,-2,1,-3);}
static inline BTPos ls_entrance(LSStation s){return ls_worldpos(s,0,1,8);}
static inline int ls_veto_for_site(uint32_t seed,int cx,int cz,int px,int pz){
 LSStation s;
 return ls_origin(seed,cx,cz,&s)&&abs(s.x-px)<=LS_RADIUS+16&&abs(s.z-pz)<=LS_RADIUS+16;
}
/* Exact separate grader for the Observatory's rotated rectangular staging.
 * Stations cannot intersect a frozen chunk containing the origin, so its
 * climate never takes the old meadow/forest fallback here. */
static inline void ls_grade(const LSWorld *w,LSStation s,int legacy,int cx,int cz,uint8_t *block){
 BTPos a=lc_rotate(-9,legacy?-6:-9,s.facing),b=lc_rotate(9,9,s.facing);
 int xlo=lc_min(a.x,b.x),xhi=lc_max(a.x,b.x),zlo=lc_min(a.z,b.z),zhi=lc_max(a.z,b.z);
 int climate=btr_climate(w->seed,w->gen,s.x,s.z);
 uint8_t surface=climate==BTR_DESERT?6:climate==BTR_SNOW?17:1;
 for(int z=0;z<16;z++)for(int x=0;x<16;x++){
  int wx=cx*16+x,wz=cz*16+z,dx=wx-s.x,dz=wz-s.z;
  int d=lc_max(0,lc_max(lc_max(xlo-dx,dx-xhi),lc_max(zlo-dz,dz-zhi)));
  if(d>3)continue;
  int natural=btr_height(w->seed,w->gen,wx,wz);
  int h=d>0?(int)round(s.y+(double)(natural-s.y)*d/4):s.y;
  for(int y=lc_max(1,lc_min(natural,h)-2);y<64;y++)
   block[btr_index(x,y,z)]=y<h-2?3:y<h?2:y==h?surface:0;
 }
}
static inline void ls_build(const LSWorld *w,LSStation s,int legacy,int cx,int cz,uint8_t *block){
 ls_grade(w,s,legacy,cx,cz,block);
 const LSWrite *writes=legacy?ls_original:ls_redesign;
 size_t n=legacy?sizeof(ls_original)/sizeof(*writes):sizeof(ls_redesign)/sizeof(*writes);
 for(size_t i=0;i<n;i++){
  LSWrite op=writes[i];BTPos p=ls_worldpos(s,op.x,op.y,op.z);
  int x=p.x-cx*16,z=p.z-cz*16;
  if((unsigned)x<16&&(unsigned)z<16&&p.y>=1&&p.y<64&&
    p.x>=-2048&&p.x<2048&&p.z>=-2048&&p.z<2048)
   block[btr_index(x,p.y,z)]=op.block;
 }
}
/* Return number of station sites applied, 0 below station generation, or -1
 * for missing integration callbacks. */
static inline int ls_overlay(const LSWorld *w,int cx,int cz,uint8_t *block){
 if(w->gen<LS_GEN)return 0;
 if(!w->veto_cell||!w->blocked_world||!w->legacy_cell)return -1;
 int x=cx*16+8,z=cz*16+8,count=0;LSStation ss[9];
 int n=ls_stations_around(w,x,z,ss);
 for(int i=0;i<n;i++){
  LSStation s=ss[i];
  if(abs(s.x-x)>LS_RADIUS+8||abs(s.z-z)>LS_RADIUS+8)continue;
  int legacy=w->legacy_cell(w->ctx,btr_div(s.x,LS_GRID),btr_div(s.z,LS_GRID));
  ls_build(w,s,legacy,cx,cz,block);count++;
 }
 return count;
}
#endif
