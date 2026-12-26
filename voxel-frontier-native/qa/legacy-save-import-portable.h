/* Portable offline import backing v1. Stream only: never opens a path, and
 * never replaces a Go or Native save. A separate transaction owns the sink. */
#ifndef VF_LEGACY_SAVE_IMPORT_PORTABLE_H
#define VF_LEGACY_SAVE_IMPORT_PORTABLE_H
#include "legacy-save-bridge-browser.h"
#include <float.h>

enum { LI_VERSION=1,LI_MAX_BYTES=192*1024*1024 };
typedef int (*LIRead)(void *,void *,size_t);       /* bytes received, or -1 */
typedef int (*LIWrite)(void *,const void *,size_t);/* 1 iff all bytes saved */
typedef struct {LIRead read;LIWrite write;void *ctx;size_t bytes,allocated;int writing,error;} LIRW;
typedef struct {LGGame game;LBMask board[LB_CELL*LB_CELL];} LIArchive;
static inline void li_dispose(LIArchive *a){lg_dispose(&a->game);memset(a->board,0,sizeof(a->board));}
static inline void li_io(LIRW *s,void *p,size_t n){
 if(s->error)return;
 if(n>LI_MAX_BYTES-s->bytes){s->error=1;return;}
 if(n&&(s->writing?(s->write&&!s->write(s->ctx,p,n)):(s->read(s->ctx,p,n)!=(int)n)))s->error=1;
 s->bytes+=n;
}
static inline void li_uint(LIRW *s,uint64_t *v,int bytes){
 uint8_t p[8]={0};
 if(s->writing)for(int i=0;i<bytes;i++)p[i]=(uint8_t)(*v>>(8*i));
 li_io(s,p,(size_t)bytes);
 if(!s->writing&&!s->error){
  *v=0;
  for(int i=0;i<bytes;i++)*v|=(uint64_t)p[i]<<(8*i);
 }
}
static inline void li_u8(LIRW *s,uint8_t *n){uint64_t v=*n;li_uint(s,&v,1);if(!s->writing)*n=(uint8_t)v;}
static inline void li_u32(LIRW *s,uint32_t *n){uint64_t v=*n;li_uint(s,&v,4);if(!s->writing)*n=(uint32_t)v;}
static inline void li_i32(LIRW *s,int *n){
 uint32_t v=(uint32_t)*n;li_u32(s,&v);
 if(!s->writing)*n=(int)(v<=INT32_MAX?(int64_t)v:(int64_t)v-INT64_C(4294967296));
}
static inline void li_real(LIRW *s,double *x){
 uint64_t v=0;if(s->writing){if(!isfinite(*x)){s->error=1;return;}memcpy(&v,x,8);}
 li_uint(s,&v,8);
 if(!s->writing){memcpy(x,&v,8);if(!isfinite(*x))s->error=1;}
}
static inline void li_count(LIRW *s,size_t *count,size_t max){
 if(s->writing&&*count>max){s->error=1;return;}
 uint32_t v=s->writing?(uint32_t)*count:0;li_u32(s,&v);
 if(v>max)s->error=1;
 else if(!s->writing)*count=v;
}
static inline int li_utf8_clean(const unsigned char *p,size_t n){
 for(size_t i=0;i<n;i++){
  unsigned c=p[i];if(c<32||c==127)return 0;
  if(c<128)continue;
  unsigned q=c>=0xf0&&c<=0xf4?3:c>=0xe0&&c<=0xef?2:c>=0xc2&&c<=0xdf?1:0;
  if(!q||q>=n-i)return 0;
  unsigned a=p[i+1];
  if((c==0xe0&&a<0xa0)||(c==0xed&&a>=0xa0)||(c==0xf0&&a<0x90)||(c==0xf4&&a>=0x90))return 0;
  for(unsigned k=0;k<q;k++)if((p[++i]&0xc0)!=0x80)return 0;
 }
 return 1;
}
static inline int li_symbol(const char *p){
 for(;*p;p++)if(!(*p>='a'&&*p<='z')&&!(*p>='0'&&*p<='9')&&*p!='_')return 0;
 return 1;
}
static inline void li_text(LIRW *s,char *p,size_t cap,int symbol){
 size_t k=0;
 if(s->writing){while(k<cap&&p[k])k++;if(k>=cap){s->error=1;return;}}
 uint8_t n=(uint8_t)k;li_u8(s,&n);
 if(s->error||n>=cap){s->error=1;return;}
 li_io(s,p,n);
 if(!s->writing)p[n]=0;
 if(!li_utf8_clean((const unsigned char *)p,n)||(symbol&&!li_symbol(p)))s->error=1;
}
static inline void *li_records(LIRW *s,size_t n,size_t stride){
 if(!n||s->error)return NULL;
 if(stride>SIZE_MAX/n||stride*n>LI_MAX_BYTES-s->allocated){s->error=1;return NULL;}
 void *p=calloc(n,stride);if(!p)s->error=1;else s->allocated+=n*stride;
 return p;
}
static inline void li_pos(LIRW *s,LGPos *p){li_i32(s,&p->x);li_i32(s,&p->y);li_i32(s,&p->z);}
static inline void li_vec(LIRW *s,LGVec *p){li_real(s,&p->x);li_real(s,&p->y);li_real(s,&p->z);}
static inline int li_allowed_block(LDWorld d,int x,int y,int z){
 int cx=btr_div(x,16),cz=btr_div(z,16);
 return y>=1&&y<64&&(lb_contains_chunk(cx,cz)||ld_valid_chunk(d,cx,cz));
}
static inline int li_allowed_vec(LDWorld d,LGVec p){
 if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||p.x< -2048||p.x>=4864||p.z< -2048||p.z>=2048||p.y<1||p.y>72)return 0;
 int x=(int)floor(p.x),z=(int)floor(p.z);
 return (x>=-2048&&x<2048&&z>=-2048&&z<2048)||ld_contains(d,x,z);
}
static inline void li_stack(LIRW *s,LGStack *v){
 li_text(s,v->id,sizeof(v->id),1);li_i32(s,&v->n);li_i32(s,&v->dur);
 if(v->id[0]?(v->n<1||v->n>64||v->dur<0):(v->n!=0||v->dur!=0))s->error=1;
}
static inline void li_bag(LIRW *s,LGStack bag[LG_SLOTS]){for(int i=0;i<LG_SLOTS;i++)li_stack(s,&bag[i]);}
static inline void li_mark(LIRW *s,LGMark *m){
 li_i32(s,&m->x);li_i32(s,&m->y);li_i32(s,&m->z);li_text(s,m->kind,sizeof(m->kind),1);
 if(strcmp(m->kind,"village")&&strcmp(m->kind,"camp")&&strcmp(m->kind,"station"))s->error=1;
}
static inline void li_order_points(LIRW *s,LGList *list,int mark){
 li_count(s,&list->len,LG_MAX_MARKS);
 if(!s->writing)list->data=li_records(s,list->len,mark?sizeof(LGMark):sizeof(LGPos));
 if(s->error||(!list->data&&list->len)){s->error=1;return;}
 for(size_t i=0;i<list->len&&!s->error;i++){
  if(mark){
   LGMark *p=(LGMark *)list->data+i,v=s->writing?*p:(LGMark){0};
   li_mark(s,&v);if(!s->writing)*p=v;
  }else{
   LGPos *p=(LGPos *)list->data+i,v=s->writing?*p:(LGPos){0};
   li_pos(s,&v);if(!s->writing)*p=v;
  }
 }
}
static inline void li_profile(LIRW *s,LGPlayer *p,LDWorld d){
 li_text(s,p->name,sizeof(p->name),0);li_vec(s,&p->pos);
 li_real(s,&p->hp);li_real(s,&p->food);li_real(s,&p->bandage_wait);li_real(s,&p->oxygen);
 if(!p->name[0]||!li_allowed_vec(d,p->pos)||p->hp<0||p->hp>20||p->food<0||p->food>20||p->bandage_wait<0||p->oxygen<0||p->oxygen>100)s->error=1;
 /* Do not carry pvp/crouch/combat transients into the offline save. */
 uint8_t flags=(p->has_depths?1:0)|(p->has_survey?2:0)|(p->has_orders?4:0);li_u8(s,&flags);
 if(flags&~7u)s->error=1;
 if(!s->writing){p->has_depths=(flags&1)!=0;p->has_survey=(flags&2)!=0;p->has_orders=(flags&4)!=0;}
 LGSurvival *v=&p->survival;
 uint8_t story=(v->sheltered?1:0)|(v->wood?2:0)|(v->bench?4:0)|(v->pick?8:0)|(v->fire?16:0)|(v->iron?32:0);
 li_u8(s,&story);li_i32(s,&v->version);li_i32(s,&v->deaths);
 if((story&~63u)||v->deaths<0||v->version<0)s->error=1;
 if(!s->writing){v->sheltered=(story&1)!=0;v->wood=(story&2)!=0;v->bench=(story&4)!=0;v->pick=(story&8)!=0;v->fire=(story&16)!=0;v->iron=(story&32)!=0;}
 li_bag(s,p->bag);
 if(p->has_depths){
  LGDepths *v=&p->depths;
  uint8_t bits=(v->visited?1:0)|(v->has_return?2:0)|(v->warden_ready?4:0)|(v->warden_defeated?8:0)|
     (v->reward_claimed?16:0)|(v->fortress_discovered?32:0)|(v->has_checkpoint?64:0);
  li_u8(s,&bits);if(bits&~127u)s->error=1;
  if(!s->writing){
   v->visited=(bits&1)!=0;v->has_return=(bits&2)!=0;v->warden_ready=(bits&4)!=0;v->warden_defeated=(bits&8)!=0;
   v->reward_claimed=(bits&16)!=0;v->fortress_discovered=(bits&32)!=0;v->has_checkpoint=(bits&64)!=0;
  }
  if(v->has_return){li_vec(s,&v->gate_return);li_real(s,&v->return_yaw);if(!li_allowed_vec(d,v->gate_return))s->error=1;}
  if(v->has_checkpoint){li_pos(s,&v->fortress_checkpoint);if(!li_allowed_block(d,v->fortress_checkpoint.x,v->fortress_checkpoint.y,v->fortress_checkpoint.z))s->error=1;}
 }
 if(p->has_survey)li_mark(s,&p->survey);
 li_order_points(s,&p->survey_log,1);
 if(p->has_orders){
  LGOrders *o=&p->orders;
  li_uint(s,&o->rev,8);li_text(s,o->id,sizeof(o->id),1);li_pos(s,&o->origin);
  li_i32(s,&o->count);li_i32(s,&o->claimed_day);li_i32(s,&o->marks);li_i32(s,&o->first_supply);
  if(o->count<0||o->marks<0||o->first_supply<0||o->first_supply>255)s->error=1;
  li_order_points(s,&o->cells,0);
 }
}
static inline void li_landmarks(LIRW *s,LGGame *g,LDWorld d){
 for(int kind=0;kind<4;kind++){
  LGList *list=kind==0?&g->chests:kind==1?&g->kilns:kind==2?&g->crops:&g->drops;
  li_count(s,&list->len,LG_MAX_RECORDS);
  if(!s->writing)list->data=li_records(s,list->len,kind==0?sizeof(LGChest):kind==1?sizeof(LGKiln):kind==2?sizeof(LGCrop):sizeof(LGDrop));
  if(s->error||(!list->data&&list->len)){s->error=1;return;}
  for(size_t i=0;i<list->len&&!s->error;i++){
   if(kind==0){
    LGChest *p=(LGChest *)list->data+i,v=s->writing?*p:(LGChest){0};
    li_i32(s,&v.x);li_i32(s,&v.y);li_i32(s,&v.z);li_bag(s,v.bag);
    if(!li_allowed_block(d,v.x,v.y,v.z))s->error=1;
    if(!s->writing)*p=v;
   }else if(kind==1){
    LGKiln *p=(LGKiln *)list->data+i,v=s->writing?*p:(LGKiln){0};
    li_i32(s,&v.x);li_i32(s,&v.y);li_i32(s,&v.z);li_stack(s,&v.input);li_stack(s,&v.fuel);li_stack(s,&v.output);
    li_real(s,&v.burn);li_real(s,&v.progress);if(!li_allowed_block(d,v.x,v.y,v.z)||v.burn<0||v.progress<0)s->error=1;
    if(!s->writing)*p=v;
   }else if(kind==2){
    LGCrop *p=(LGCrop *)list->data+i,v=s->writing?*p:(LGCrop){0};
    li_i32(s,&v.x);li_i32(s,&v.y);li_i32(s,&v.z);li_real(s,&v.remaining);
    if(!li_allowed_block(d,v.x,v.y,v.z))s->error=1;
    if(!s->writing)*p=v;
   }else{
    LGDrop *p=(LGDrop *)list->data+i,v=s->writing?*p:(LGDrop){0};
    /* The Go entity identifier is unnecessary in the offline world. */
    li_text(s,v.item,sizeof(v.item),1);li_i32(s,&v.n);li_i32(s,&v.dur);li_vec(s,&v.pos);li_real(s,&v.age);li_real(s,&v.vy);
    if(!v.item[0]||v.n<1||v.n>64||v.dur<0||!li_allowed_vec(d,v.pos)||v.age<0)s->error=1;
    if(!s->writing)*p=v;
   }
  }
 }
}
static inline void li_terrain(LIRW *s,LIArchive *a,const LBBridge *b){
 LVFWorld *w=&a->game.world;
 uint8_t flags=0;
 if(s->writing){
  w->seed=b->world.villages.seed;
  flags=(b->world.spruce_species?1:0)|(b->world.caves_legacy?2:0)|(b->world.woven_caves?4:0)|(b->world.depths_legacy?8:0);
 }
 li_u32(s,&w->seed);li_u8(s,&flags);
 if((flags&~15u)||((flags&6u)==6u))s->error=1;
 w->gen=14;w->spruce=(flags&1)!=0;w->cave_layout=flags&2?1:flags&4?3:2;w->depths_layout=flags&8?1:2;
 w->survey_redesign=1;w->ramp_patch=1;
 for(size_t i=0;i<LB_CELL*LB_CELL&&!s->error;i++){
  LBMask m=s->writing?b->board[i]:(LBMask){0};uint32_t f=m.flags;
  /* Encode packed board flags in a fixed, endian-stable word. */
  li_u32(s,&f);li_u8(s,&m.preserve);li_u8(s,&m.ramps);
  if((f&~0x0f87u)||(m.preserve!=0&&m.preserve!=12&&m.preserve!=13)||(m.ramps&~3u))s->error=1;
  if(!s->writing){m.flags=(uint16_t)f;a->board[i]=m;}
 }
 if(s->writing)w->village_count=b->world.villages.legacy_count;
 li_count(s,&w->village_count,8192);
 if(!s->writing)w->villages=li_records(s,w->village_count,sizeof(*w->villages));
 static const char *const biomes[]={"","meadow","forest","desert","acacia","birch","cherry","snow","ocean"};
 for(size_t i=0;i<w->village_count&&!s->error;i++){
  SVVillage v=s->writing?b->villages[i]:(SVVillage){0};uint8_t biome=(uint8_t)v.biome;
  li_i32(s,&v.x);li_i32(s,&v.y);li_i32(s,&v.z);li_u8(s,&biome);li_i32(s,&v.layout);
  if(biome<1||biome>BTR_COAST||v.x< -2048||v.x>=2048||v.z< -2048||v.z>=2048||v.y<1||v.y>=64){s->error=1;break;}
  if(!s->writing){
   w->villages[i]=(LVFVillage){.x=v.x,.y=v.y,.z=v.z,.legacy=1,.layout=v.layout};
   strcpy(w->villages[i].biome,biomes[biome]);
  }
 }
 LDWorld d={w->seed,w->depths_layout==1};LDFort f=ld_fort(d);
 if(s->writing)w->edit_count=b->edit_count;
 li_count(s,&w->edit_count,LVF_MAX_EDITS);
 if(!s->writing)w->edits=li_records(s,w->edit_count,sizeof(*w->edits));
 uint32_t prior=0;
 for(size_t i=0;i<w->edit_count&&!s->error;i++){
  uint32_t key=s->writing?b->edits[i].key:0;uint8_t block=s->writing?b->edits[i].block:0;
  li_u32(s,&key);li_u8(s,&block);
  int cx=(int)(key>>22)-128,cz=(int)(key>>14&255)-128,off=(int)(key&16383u);
  LVFEdit e={cx*16+off%16,off/256,cz*16+off/16%16,block};
  if((i&&key<=prior)||!lb_valid_edit(d,f,e)){s->error=1;break;}
  prior=key;if(!s->writing)w->edits[i]=e;
 }
 if(s->writing){
  w->frozen_count=0;
  for(size_t i=0;i<b->frozen_count;i++){
   const LVFFrozen *v=b->frozen[i];
   if(i+1==b->frozen_count||v->x!=b->frozen[i+1]->x||v->z!=b->frozen[i+1]->z)w->frozen_count++;
  }
 }
 li_count(s,&w->frozen_count,LVF_MAX_FROZEN);
 if(!s->writing)w->frozen=li_records(s,w->frozen_count,sizeof(*w->frozen));
 size_t it=0;
 prior=0;
 for(size_t i=0;i<w->frozen_count&&!s->error;i++){
  if(s->writing){
   while(it+1<b->frozen_count&&b->frozen[it]->x==b->frozen[it+1]->x&&b->frozen[it]->z==b->frozen[it+1]->z)it++;
  }
  LVFFrozen *out=s->writing?NULL:&w->frozen[i];
  const LVFFrozen *in=s->writing?b->frozen[it++]:out;
  int x=s->writing?in->x:0,z=s->writing?in->z:0;
  li_i32(s,&x);li_i32(s,&z);
  if(!lb_contains_chunk(x,z)&&!ld_valid_chunk(d,x,z)){s->error=1;break;}
  uint32_t key=lb_chunk_key(x,z);
  if(i&&key<=prior){s->error=1;break;}prior=key;
  if(s->writing)li_io(s,(void *)in->data,16384);
  else{out->x=x;out->z=z;li_io(s,out->data,16384);}
 }
}
static inline int li_host_ok(void){
 return sizeof(double)==8&&FLT_RADIX==2&&DBL_MANT_DIG==53&&DBL_MAX_EXP==1024&&sizeof(int)==4;
}
static inline void li_header(LIRW *s){
 static const uint8_t magic[]={ 'V','F','I','M','P','O','R','T' };
 uint8_t prefix[sizeof(magic)]={0};
 if(s->writing)memcpy(prefix,magic,sizeof(magic));
 li_io(s,prefix,sizeof(prefix));
 uint32_t version=LI_VERSION;li_u32(s,&version);
 if(memcmp(prefix,magic,sizeof(magic))||version!=LI_VERSION)s->error=1;
}
static inline int li_write_normalized(LIWrite write,void *ctx,const LBBridge *b,const LGGame *g,size_t selected){
 if(!write||!b||!g||!li_host_ok()||selected>=g->players.len||!g->players.data||
    b->world.villages.seed!=g->world.seed||b->world.villages.ctx!=b)return 0;
 /* Side-effect-free validation before beginning to publish bytes. The caller
  * must stage a new file and discard it on any I/O failure. */
 for(int pass=0;pass<2;pass++){
  LIRW s={.write=pass?write:NULL,.ctx=ctx,.writing=1};
  LIArchive tmp={0};
  tmp.game.time=g->time;tmp.game.chests=g->chests;tmp.game.kilns=g->kilns;tmp.game.crops=g->crops;tmp.game.drops=g->drops;
  li_header(&s);li_terrain(&s,&tmp,b);
  LDWorld d={tmp.game.world.seed,tmp.game.world.depths_layout==1};
  li_real(&s,&tmp.game.time);
  LGPlayer p=((const LGPlayer *)g->players.data)[selected];li_profile(&s,&p,d);li_landmarks(&s,&tmp.game,d);
  if(s.error)return 0;
 }
 return 1;
}
/* Public export: construct the derived bridge from this very game, not a
 * caller-supplied bridge that could belong to another same-seed save. */
static inline int li_export_stream(LIWrite write,void *ctx,const LGGame *g,size_t selected){
 if(!write||!g||selected>=g->players.len||!g->players.data)return 0;
 LBBridge bridge={0};
 if(!lb_build(&bridge,&g->world,g))return 0;
 int ok=li_write_normalized(write,ctx,&bridge,g,selected);
 lb_dispose(&bridge);return ok;
}
static inline int li_import_stream(LIRead read,void *ctx,LIArchive *out){
 if(!read||!out||!li_host_ok())return 0;
 LIRW s={.read=read,.ctx=ctx};
 LIArchive a={0};li_header(&s);li_terrain(&s,&a,NULL);
 LDWorld d={a.game.world.seed,a.game.world.depths_layout==1};
 li_real(&s,&a.game.time);
 if(!s.error){
  a.game.players.data=li_records(&s,1,sizeof(LGPlayer));
  if(a.game.players.data){a.game.players.len=1;li_profile(&s,a.game.players.data,d);}
 }
 li_landmarks(&s,&a.game,d);
 uint8_t trailing;
 if(s.error||read(ctx,&trailing,1)!=0){li_dispose(&a);return 0;}
 *out=a;return 1;
}
static inline int li_build(const LIArchive *a,LBBridge *b){
 if(!a||!b||a->game.players.len!=1||!a->game.players.data)return 0;
 if(!lb_build(b,&a->game.world,&a->game))return 0;
 memcpy(b->board,a->board,sizeof(b->board));return 1;
}
static inline int li_reexport_stream(LIWrite write,void *ctx,const LIArchive *archive){
 if(!write||!archive)return 0;
 LBBridge bridge={0};
 if(!li_build(archive,&bridge))return 0;
 int ok=li_write_normalized(write,ctx,&bridge,&archive->game,0);
 lb_dispose(&bridge);return ok;
}
#endif
