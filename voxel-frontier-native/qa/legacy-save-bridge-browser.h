/* No-write BPWorld adapter over immutable, parsed Go snapshots. Owns only
 * derived indices and migration masks. Keep the parsed snapshot alive. */
#ifndef VF_LEGACY_SAVE_BRIDGE_BROWSER_H
#define VF_LEGACY_SAVE_BRIDGE_BROWSER_H
#include "legacy-save-game.h"
#include "world-compose-browser.h"

enum { LB_CELL=64,LB_MIN_CELL=-32,LB_MAX_CELL=32 };
typedef struct {uint32_t key,ordinal;uint8_t block;} LBEdit;
typedef struct {uint16_t flags;uint8_t preserve,ramps;} LBMask;
enum { LB_VETO=1u<<0,LB_OLD_STATION=1u<<1,LB_OLD_HARBOR=1u<<2 };
typedef struct {
 BPWorld world;
 const LVFFrozen **frozen;size_t frozen_count;
 LBEdit *edits;size_t edit_count;
 SVVillage *villages;
 LBMask board[LB_CELL*LB_CELL];
} LBBridge;
static inline void lb_dispose(LBBridge *b){
 free(b->frozen);free(b->edits);free(b->villages);*b=(LBBridge){0};
}
static inline LBMask *lb_cell(LBBridge *b,int x,int z){
 if(x<LB_MIN_CELL||x>=LB_MAX_CELL||z<LB_MIN_CELL||z>=LB_MAX_CELL)return NULL;
 return &b->board[(z-LB_MIN_CELL)*LB_CELL+x-LB_MIN_CELL];
}
static inline SVCellState lb_village_state(void *ctx,int x,int z){
 LBMask *m=lb_cell(ctx,x,z);
 return m?(SVCellState){m->preserve,m->flags&0x0f80u,(m->flags&LB_OLD_HARBOR)!=0}:(SVCellState){0};
}
static inline int lb_station_veto(void *ctx,int x,int z){
 LBMask *m=lb_cell(ctx,x,z);return m&&(m->flags&LB_VETO);
}
static inline int lb_station_legacy(void *ctx,int x,int z){
 LBMask *m=lb_cell(ctx,x,z);return m&&(m->flags&(LB_VETO|LB_OLD_STATION))==LB_OLD_STATION;
}
static inline int lb_ramp_veto(void *ctx,int x,int z,int side){
 LBMask *m=lb_cell(ctx,x,z);return m&&(side==0||side==1)&&(m->ramps&(1u<<side));
}
static inline void lb_add_ramp(void *ctx,int x,int z,int side){
 LBMask *m=lb_cell(ctx,x,z);if(m&&(side==0||side==1))m->ramps|=(uint8_t)(1u<<side);
}
static inline int lb_contains_chunk(int cx,int cz){
 return cx>=-128&&cx<128&&cz>=-128&&cz<128;
}
static inline uint32_t lb_chunk_key(int cx,int cz){
 return ((uint32_t)(cx+128)<<8)|(uint32_t)(cz+128);
}
static inline int lb_frozen_cmp(const void *aa,const void *bb){
 const LVFFrozen *a=*(const LVFFrozen *const *)aa,*b=*(const LVFFrozen *const *)bb;
 uint32_t ka=lb_chunk_key(a->x,a->z),kb=lb_chunk_key(b->x,b->z);
 if(ka!=kb)return ka>kb?1:-1;
 return a>b?1:a<b?-1:0; /* input-slice order: same allocation */
}
static inline const LVFFrozen *lb_find_frozen(const LBBridge *b,int cx,int cz){
 if(cx< -128||cx>303||cz< -128||cz>127)return NULL;
 uint32_t key=lb_chunk_key(cx,cz);size_t lo=0,hi=b->frozen_count;
 while(lo<hi){
  size_t i=lo+(hi-lo)/2;const LVFFrozen *f=b->frozen[i];
  if(lb_chunk_key(f->x,f->z)<=key)lo=i+1;else hi=i;
 }
 if(!lo)return NULL;
 const LVFFrozen *f=b->frozen[lo-1];return f->x==cx&&f->z==cz?f:NULL;
}
static inline int lb_frozen_present(void *ctx,int x,int z){return lb_find_frozen(ctx,x,z)!=NULL;}
static inline int lb_frozen_read(void *ctx,int x,int z,uint8_t out[16384]){
 const LVFFrozen *f=lb_find_frozen(ctx,x,z);
 if(!f)return 0;
 memcpy(out,f->data,sizeof(f->data));return 1;
}
static inline int lb_edit_cmp(const void *aa,const void *bb){
 const LBEdit *a=aa,*b=bb;
 if(a->key!=b->key)return a->key>b->key?1:-1;
 return a->ordinal>b->ordinal?1:a->ordinal<b->ordinal?-1:0;
}
static inline void lb_edits(void *ctx,int cx,int cz,uint8_t out[16384]){
 const LBBridge *b=ctx;
 if(cx< -128||cx>303||cz< -128||cz>127)return;
 uint32_t start=lb_chunk_key(cx,cz)<<14;size_t lo=0,hi=b->edit_count;
 while(lo<hi){size_t i=lo+(hi-lo)/2;if(b->edits[i].key<start)lo=i+1;else hi=i;}
 for(size_t i=lo;i<b->edit_count&&b->edits[i].key-start<16384;i++)
  out[b->edits[i].key-start]=b->edits[i].block;
}
static inline int lb_fixed(LDWorld w,LDFort site,LVFEdit e){
 if(!ld_contains(w,e.x,e.z))return 0;
 if(e.x>=4109&&e.x<=4113&&e.z>=-1&&e.z<=1&&e.y>=29&&e.y<=32)return 1;
 BTPos a=ld_at(site,(BTPos){4192,30,0}),c=ld_at(site,(BTPos){4200,30,0});
 return e.y>=29&&e.y<=32&&((a.x==e.x&&a.z==e.z)||(c.x==e.x&&c.z==e.z));
}
static inline int lb_valid_edit(LDWorld w,LDFort site,LVFEdit e){
 if(e.y<1||e.y>=64||!(e.block<=72||(e.block>=80&&e.block<=126&&(e.block-80)%8<=6)))return 0;
 int cx=btr_div(e.x,16),cz=btr_div(e.z,16);
 return (lb_contains_chunk(cx,cz)||ld_valid_chunk(w,cx,cz))&&!ld_locked(w,e.x,e.y,e.z)&&!lb_fixed(w,site,e);
}
static inline int lb_biome(const char *s){
 static const char *const names[]={"","meadow","forest","desert","acacia","birch","cherry","snow","ocean"};
 for(int i=1;i<=BTR_COAST;i++)if(!strcmp(s,names[i]))return i;
 return 0;
}
static inline void lb_restore_marks(LBBridge *b,const LVFWorld *save){
 for(int kind=0;kind<LVF_MARK_TYPE_COUNT;kind++){
  const LVFMarkerList list=save->marks[kind];
  for(size_t i=0;i<list.count;i++){
   LVFMarker a=list.data[i];LBMask *m=lb_cell(b,a.x,a.z);
   if(!m)continue;
   switch(kind){
    case LVF_SURVEY_VETO:m->flags|=LB_VETO;break;
    case LVF_LEGACY_STATION:if(!(m->flags&LB_VETO))m->flags|=LB_OLD_STATION;break;
    case LVF_EXPEDITION:if(a.value==12||a.value==13)m->preserve=(uint8_t)a.value;break;
    case LVF_RAMP:lb_add_ramp(b,a.x,a.z,a.value);break;
    case LVF_HARBOR:m->flags|=LB_OLD_HARBOR;break;
    default:m->flags|=(uint16_t)(1u<<(7+kind-LVF_V7));break;
   }
  }
 }
}
static inline void lb_station_near(LBBridge *b,int x,int z,int veto){
 const int radius=LS_RADIUS+16;
 if(x< -2048-radius||x>=2048+radius||z< -2048-radius||z>=2048+radius||
    (!veto&&(x< -2048||x>=2048||z< -2048||z>=2048)))return;
 for(int j=btr_div(z-radius,LS_GRID);j<=btr_div(z+radius,LS_GRID);j++)
 for(int i=btr_div(x-radius,LS_GRID);i<=btr_div(x+radius,LS_GRID);i++){
  LBMask *m=lb_cell(b,i,j);
  if(m&&ls_veto_for_site(b->world.villages.seed,i,j,x,z))m->flags|=veto?LB_VETO:LB_OLD_STATION;
 }
}
static inline void lb_journal(LBBridge *b,const LGMark *mark){
 int x=mark->x,z=mark->z;
 if(strcmp(mark->kind,"station")||x< -2048||x>=2048||z< -2048||z>=2048)return;
 int cx=btr_div(x,LS_GRID),cz=btr_div(z,LS_GRID);
 LSStation s;LBMask *m=lb_cell(b,cx,cz);
 if(m&&!(m->flags&LB_VETO)&&ls_origin(b->world.villages.seed,cx,cz,&s)&&s.x==x&&s.z==z)m->flags|=LB_OLD_STATION;
}
static inline void lb_village_near(LBBridge *b,int x,int z,int gen){
 enum { radius=48, cell=128 };
 if(x< -2048-radius||x>=2048+radius||z< -2048-radius||z>=2048+radius)return;
 SVWorld w=b->world.villages;w.gen=gen;
 for(int j=btr_div(z-radius,cell);j<=btr_div(z+radius,cell);j++)
 for(int i=btr_div(x-radius,cell);i<=btr_div(x+radius,cell);i++){
  LBMask *m=lb_cell(b,i,j);SVVillage v;
  if(!m||m->preserve||(m->flags&0x0f80u))continue;
  uint32_t h=btr_hash(i,119,j,w.seed);
  int ax=i*128+40+(int)((h>>8)%48),az=j*128+40+(int)((h>>16)%48);
  if(abs(ax-x)<=radius&&abs(az-z)<=radius&&btr_height(w.seed,gen,ax,az)<20)m->flags|=LB_OLD_HARBOR;
  if(sv_village_at(w,i,j,&v)&&abs(v.x-x)<=radius&&abs(v.z-z)<=radius){
   if(gen<12)m->flags|=(uint16_t)(1u<<gen);else m->preserve=(uint8_t)gen;
  }
 }
}
static inline void lb_activity(LBBridge *b,const LVFWorld *w,BTPos p){
 if(p.x< -2112||p.x>2112||p.z< -2112||p.z>2112)return;
 if(w->gen<LS_GEN)lb_station_near(b,p.x,p.z,1);
 else if(!w->survey_redesign)lb_station_near(b,p.x,p.z,0);
 if(w->gen<SV_CROSSROAD_GEN)lb_village_near(b,p.x,p.z,w->gen);
 else if(!w->ramp_patch)sr_protect((SRWorld){b->world.villages,b,lb_ramp_veto,lb_add_ramp},p);
}
static inline void lb_decimal_activity(LBBridge *b,const LVFWorld *w,LGVec p){
 if(p.x< -2112||p.x>=2113||p.z< -2112||p.z>=2113)return;
 lb_activity(b,w,(BTPos){(int)floor(p.x),0,(int)floor(p.z)});
}
/* Init into a fresh out; keep its address and the input save/game stable for
 * its lifetime. Returns 0 without changing out for unsupported generations,
 * inconsistent pointers, future world keys, or resource/geometry limits. */
static inline int lb_build(LBBridge *out,const LVFWorld *save,const LGGame *game){
 if(!out||!save||(game&&save!=&game->world)||save->gen<7||save->gen>14||save->other_terrain_fields)return 0;
 if(save->edit_count>LVF_MAX_EDITS||save->frozen_count>LVF_MAX_FROZEN||save->village_count>8192)return 0;
 LBBridge b={0};
 LDWorld d={save->seed,(game?lg_depths_layout(game):lvf_depths_world_only(save))==1};
 LDFort fort=ld_fort(d);
 b.world=(BPWorld){.villages={.seed=save->seed,.gen=14,.ctx=&b,.frozen=lb_frozen_present,.cell_state=lb_village_state},
  .spruce_species=save->spruce,.woven_caves=lvf_woven_caves(save),.caves_legacy=lvf_legacy_caves(save),.depths_legacy=d.legacy,
  .station_veto=lb_station_veto,.station_legacy=lb_station_legacy,.frozen_chunk=lb_frozen_read,.edit_overlay=lb_edits,.ramp_veto=lb_ramp_veto};
 if(save->frozen_count){
  b.frozen=malloc(save->frozen_count*sizeof(*b.frozen));if(!b.frozen)goto fail;
  for(size_t i=0;i<save->frozen_count;i++){
   const LVFFrozen *f=&save->frozen[i];
   if(lb_contains_chunk(f->x,f->z)||ld_valid_chunk(d,f->x,f->z))b.frozen[b.frozen_count++]=f;
  }
  qsort(b.frozen,b.frozen_count,sizeof(*b.frozen),lb_frozen_cmp);
 }
 if(save->village_count){
  b.villages=malloc(save->village_count*sizeof(*b.villages));if(!b.villages)goto fail;
  for(size_t i=0;i<save->village_count;i++){
   LVFVillage v=save->villages[i];int biome=lb_biome(v.biome);
   if(v.x< -2048||v.x>=2048||v.z< -2048||v.z>=2048||v.y<1||v.y>=64||!biome||!v.legacy)goto fail;
   b.villages[i]=(SVVillage){v.x,v.y,v.z,biome,v.legacy,v.layout};
  }
  b.world.villages.legacy=b.villages;b.world.villages.legacy_count=save->village_count;
 }
 lb_restore_marks(&b,save);
 if(save->edit_count){
  b.edits=malloc(save->edit_count*sizeof(*b.edits));if(!b.edits)goto fail;
  for(size_t i=0;i<save->edit_count;i++){
   LVFEdit e=save->edits[i];
   if(!lb_valid_edit(d,fort,e))continue;
   int cx=btr_div(e.x,16),cz=btr_div(e.z,16);
   uint32_t key=(lb_chunk_key(cx,cz)<<14)+(uint32_t)btr_index(e.x-cx*16,e.y,e.z-cz*16);
   b.edits[b.edit_count++]=(LBEdit){key,(uint32_t)i,e.block};
   lb_activity(&b,save,(BTPos){e.x,e.y,e.z});
  }
  qsort(b.edits,b.edit_count,sizeof(*b.edits),lb_edit_cmp);
  size_t count=0;
  for(size_t i=0;i<b.edit_count;i++)if(i+1==b.edit_count||b.edits[i].key!=b.edits[i+1].key)b.edits[count++]=b.edits[i];
  b.edit_count=count;
 }
 if(game){
  const LGPlayer *p=game->players.data;
  for(size_t i=0;i<game->players.len;i++){
   lb_decimal_activity(&b,save,p[i].pos);
   if(save->gen>=LS_GEN&&!save->survey_redesign){
    if(p[i].has_survey)lb_journal(&b,&p[i].survey);
    const LGMark *m=p[i].survey_log.data;
    for(size_t j=0;j<p[i].survey_log.len;j++)lb_journal(&b,&m[j]);
   }
  }
  const LGChest *ch=game->chests.data;
  for(size_t i=0;i<game->chests.len;i++)lb_activity(&b,save,(BTPos){ch[i].x,ch[i].y,ch[i].z});
  const LGKiln *k=game->kilns.data;
  for(size_t i=0;i<game->kilns.len;i++)lb_activity(&b,save,(BTPos){k[i].x,k[i].y,k[i].z});
  const LGCrop *c=game->crops.data;
  for(size_t i=0;i<game->crops.len;i++)lb_activity(&b,save,(BTPos){c[i].x,c[i].y,c[i].z});
  const LGDrop *dr=game->drops.data;
  for(size_t i=0;i<game->drops.len;i++)lb_decimal_activity(&b,save,dr[i].pos);
 }
 *out=b;out->world.villages.ctx=out;return 1;
fail:
 lb_dispose(&b);return 0;
}
#endif
