#ifndef VF_NATIVE_IMPORT_STAGE_INC
#define VF_NATIVE_IMPORT_STAGE_INC
/* Imported portable archive -> bounded Native solo projection.
 * Include from solo.c after the simulation structs/helpers are available.
 * This file deliberately does not open, save, activate on, or select a profile. */
#include "qa/legacy-save-import-portable.h"

typedef struct {
 LBBridge base;BPCache cache;
 VFState player;
 Container containers[VF_CONTAINERS];int ncontainers;int with_delta,crouched;
 Crop crops[FARM_LIMIT];int ncrops;
 NativeDrop drops[DROP_MAX];int ndrops;
 NDProgress depths;
 Place route,visited[NATIVE_MARKS];int nvisited;
 uint64_t order_rev;
 int order_id,order_count,order_cells,order_day,order_marks,order_supplies;
 FieldPoint order_origin,order_points[FIELD_MAX_CELLS];
 double bandage_until,air_time;
 /* Preserve non-UI metadata for runtime-owning archive code; not mapped onto
    unrelated fields in VFState. Keep this sidecar when rewriting an archive. */
 char display_name[sizeof(((LGPlayer *)0)->name)];
 LGSurvival survival;
} NIStage;

static inline LDWorld ni_realm(const BPWorld *world){
 return (LDWorld){world->villages.seed,world->depths_legacy};
}
static inline int ni_fail(char *msg,const char *reason){return reply(msg,reason);}
static inline void ni_dispose(NIStage *s){if(s){lb_dispose(&s->base);free(s);}}
static int ni_chunk_block(void *ctx,int x,int y,int z){
 NIStage *s=ctx;
 if(y<0||y>=64)return 0;
 if(s->with_delta){unsigned i=address(x,y,z);if(edit_index[i])return edit[edit_index[i]-1].b;}
 int cx=btr_div(x,16),cz=btr_div(z,16);
 const BPCCell *tile=bpc_chunk(&s->cache,&s->base.world,1,cx,cz);
 return tile?tile->blocks[btr_index(x-cx*16,y,z-cz*16)]:STONE;
}
static inline int ni_supported_item(const char *id){
 /* known_item has a small generation-gated branch and block aliases. Do not
  * switch live world_gen during preflight just to check canonical IDs. */
 static const char *const extra[]={"depths_stone","depths_brick","depths_cinder","depths_bark","vine",
  "ember_core","bone_shard","basalt_seal","warden_heart"};
 for(size_t i=0;i<sizeof(extra)/sizeof(*extra);i++)if(!strcmp(id,extra[i]))return 1;
 return known_item(id);
}
static inline int ni_stack(const LGStack *a,VFStack *b){
 if(!a->id[0])return a->n==0&&a->dur==0;
 size_t n=strlen(a->id);
 int life=item_life(a->id);
 if(n>=sizeof(b->id)||!ni_supported_item(a->id)||a->n<1||a->n>stack_limit(a->id)||
    (life?(a->dur<1||a->dur>life):a->dur!=0))return 0;
 memcpy(b->id,a->id,n+1);b->count=a->n;b->durability=a->dur;return 1;
}
static inline int ni_route(LGMark m,Place *out){
 int kind=!strcmp(m.kind,"village")?GEOVILLAGE:!strcmp(m.kind,"camp")?NL_CAMP:!strcmp(m.kind,"station")?GEOOBS:0;
 if(!kind||!lb_contains_chunk(btr_div(m.x,16),btr_div(m.z,16))||m.y<1||m.y>=64)return 0;
 *out=(Place){.x=m.x,.y=m.y,.z=m.z,.kind=kind,.valid=1};return 1;
}
static inline int ni_landmark_taken(const NIStage *s,int x,int y,int z){
 for(int i=0;i<s->ncontainers;i++)if(s->containers[i].x==x&&s->containers[i].y==y&&s->containers[i].z==z)return 1;
 return 0;
}
static inline int ni_order(NIStage *s,const LGPlayer *q){
 if(!q->has_orders)return 1;
 const LGOrders *o=&q->orders;
 if(o->rev>=UINT64_C(9007199254740992))return 0; /* safe JS/native save counter */
 s->order_rev=o->rev;s->order_marks=lc_min(FIELD_MAX_MARKS,lc_max(0,o->marks));
 s->order_day=lc_max(0,o->claimed_day);s->order_supplies=o->first_supply&7;
 for(int i=1;i<=VF_F_GARDEN;i++)if(!strcmp(vf_field_id(i),o->id)){s->order_id=i;break;}
 if(!s->order_id)return 1; /* same inactive reset as Go restoreFieldOrders */
 const int id=s->order_id,goal=field_goals[id];
 s->order_origin=(FieldPoint){o->origin.x,o->origin.y,o->origin.z};
 if(id==VF_F_STONE||id==VF_F_TIMBER||id==VF_F_ANGLING){
  s->order_count=lc_max(0,lc_min(goal,o->count));return 1;
 }
 const LGPos *m=o->cells.data;
 if(o->cells.len&&!m)return 0;
 LDWorld d=ni_realm(&s->base.world);
 for(size_t j=0;j<o->cells.len&&s->order_cells<goal;j++){
  FieldPoint c={m[j].x,m[j].y,m[j].z};
  int valid=id==VF_F_SCOUT?(c.y==0&&lb_contains_chunk(c.x,c.z)&&!field_solo_same(c,s->order_origin)):
   li_allowed_block(d,c.x,c.y,c.z);
  for(int k=0;k<s->order_cells&&valid;k++)if(field_solo_same(s->order_points[k],c))valid=0;
  if(valid)s->order_points[s->order_cells++]=c;
 }
 return 1;
}
/* Success yields heap-resident stage. Failure leaves output untouched and
 * does not modify globals, the archive, or any file. Check capacity before
 * indexing arrays; unsupported slots/locations don't disappear silently. */
static inline int ni_prepare_view(const LIArchive *a,const LGGame *g,int with_delta,NIStage **out,char *msg){
 if(!a||!g||!out||g->players.len!=1||!g->players.data)return ni_fail(msg,"Выбери одного персонажа");
 const LGPlayer *q=g->players.data;
 if(g->chests.len>VF_CONTAINERS||g->kilns.len>(size_t)VF_CONTAINERS-g->chests.len||
    g->crops.len>FARM_LIMIT||g->drops.len>DROP_MAX||q->survey_log.len>NATIVE_MARKS)
  return ni_fail(msg,"Этот мир превышает лимиты хранилищ, грядок, предметов или дневника");
 if((g->chests.len&&!g->chests.data)||(g->kilns.len&&!g->kilns.data)||(g->crops.len&&!g->crops.data)||
    (g->drops.len&&!g->drops.data)||(q->survey_log.len&&!q->survey_log.data))return ni_fail(msg,"Архив неполный");
 NIStage *s=calloc(1,sizeof(*s));if(!s)return ni_fail(msg,"Не хватило памяти");
 const char *error="Не удалось собрать карту из архива";
 if(!li_build(a,&s->base))goto bad;
 s->with_delta=with_delta;
 LDWorld d=ni_realm(&s->base.world);
 error="Позиция или параметры персонажа не поддерживаются";
 if(!li_allowed_vec(d,q->pos)||q->pos.y>66||!isfinite(g->time)||g->time<0||g->time>=1e12||
    !isfinite(q->hp)||q->hp<0||q->hp>20||!isfinite(q->food)||q->food<0||q->food>20||
    !isfinite(q->oxygen)||q->oxygen<0||q->oxygen>20||!isfinite(q->bandage_wait)||q->bandage_wait<0||q->bandage_wait>12)goto bad;
 s->player=(VFState){.seed=s->base.world.villages.seed,.x=q->pos.x,.y=q->pos.y,.z=q->pos.z,
  .time=g->time,.hp=q->hp,.food=q->food,.oxygen=q->oxygen,.eye=1.62,.world_gen=2};
 s->bandage_until=g->time+q->bandage_wait;s->air_time=12*(1-q->oxygen/20);
 memcpy(s->display_name,q->name,sizeof(s->display_name));s->survival=q->survival;
 s->player.survival_flags=(q->survival.wood?1u:0u)|(q->survival.bench?2u:0u)|(q->survival.pick?4u:0u)|
   (q->survival.fire?8u:0u)|(q->survival.iron?16u:0u);
 s->player.deaths=q->survival.deaths;s->player.sheltered=q->survival.sheltered;
 if(q->has_depths){
  const LGDepths *v=&q->depths;
  if(v->has_return&&(!li_allowed_vec(d,v->gate_return)||ld_contains(d,(int)floor(v->gate_return.x),(int)floor(v->gate_return.z))))goto bad;
  if(v->has_checkpoint){
   BTPos cp=nd_checkpoint(d);
   /* Go repairs a stale checkpoint to the exact deterministic seed/site. */
   if(!v->fortress_discovered&&!v->warden_ready&&!v->warden_defeated&&!v->reward_claimed&&
      (cp.x!=v->fortress_checkpoint.x||cp.y!=v->fortress_checkpoint.y||cp.z!=v->fortress_checkpoint.z))goto bad;
  }
  s->depths=(NDProgress){.back={v->gate_return.x,v->gate_return.y,v->gate_return.z},
   .yaw=v->return_yaw,.visited=v->visited,.has_back=v->has_return,.ready=v->warden_ready,
   .defeated=v->warden_defeated,.reward=v->reward_claimed,
   .discovered=v->fortress_discovered||v->warden_ready||v->warden_defeated||v->reward_claimed};
 }
 if(ld_contains(d,(int)floor(q->pos.x),(int)floor(q->pos.z)))s->depths.visited=1;
 BPhWorld body_world={ni_chunk_block,s};
 BPhVec feet={q->pos.x,q->pos.y,q->pos.z};
 if(bph_box(body_world,feet,.29,1.8)){
  /* V9 has no stance field. Infer a safe pose from the saved effective
   * terrain with the very same 1.5-block body used by bph_step. An imported
   * Go snapshot still takes the original standing-only fit check. */
  if(!s->with_delta||bph_box(body_world,feet,.29,1.5)){
   error="Персонаж внутри блока: нужен отдельный перенос в безопасную точку";goto bad;
  }
  s->crouched=1;s->player.eye=1.27;
 }
 error="В рюкзаке есть предмет, не поддерживаемый нативной версией";
 for(int i=0;i<VF_SLOTS;i++)if(!ni_stack(&q->bag[i],&s->player.bag[i]))goto bad;
 error="Сундук не совпадает с миром, имеет дубликат или содержит больше поддерживаемых слотов";
 const LGChest *ch=g->chests.data;
 for(size_t i=0;i<g->chests.len;i++){
  const LGChest *v=&ch[i];
  if(!li_allowed_block(d,v->x,v->y,v->z)||ni_chunk_block(s,v->x,v->y,v->z)!=CHEST||ni_landmark_taken(s,v->x,v->y,v->z))goto bad;
  Container *t=&s->containers[s->ncontainers++];*t=(Container){.x=v->x,.y=v->y,.z=v->z,.b=CHEST};
  for(int j=0;j<27;j++)if(!ni_stack(&v->bag[j],&t->bag[j]))goto bad;
  for(int j=27;j<LG_SLOTS;j++)if(v->bag[j].id[0]||v->bag[j].n||v->bag[j].dur)goto bad;
 }
 error="Печь или её содержимое не поддерживается нативной версией";
 const LGKiln *ki=g->kilns.data;
 for(size_t i=0;i<g->kilns.len;i++){
  const LGKiln *v=&ki[i];
  if(!li_allowed_block(d,v->x,v->y,v->z)||ni_chunk_block(s,v->x,v->y,v->z)!=KILN||ni_landmark_taken(s,v->x,v->y,v->z)||
     !isfinite(v->burn)||v->burn<0||v->burn>32||!isfinite(v->progress)||v->progress<0||v->progress>8||
     (v->input.n&&!cook_result(v->input.id))||(v->fuel.n&&!burn(v->fuel.id)))goto bad;
  Container *t=&s->containers[s->ncontainers++];*t=(Container){.x=v->x,.y=v->y,.z=v->z,.b=KILN,.fuel=v->burn,.progress=v->progress};
  if(!ni_stack(&v->input,&t->bag[0])||!ni_stack(&v->fuel,&t->bag[1])||!ni_stack(&v->output,&t->bag[2]))goto bad;
 }
 error="Грядка не совпадает с сохранённым миром";
 const LGCrop *cr=g->crops.data;
 for(size_t i=0;i<g->crops.len;i++){
  const LGCrop *v=&cr[i];
  if(!li_allowed_block(d,v->x,v->y,v->z)||!isfinite(v->remaining)||v->remaining>1e12-g->time)goto bad;
  int id=ni_chunk_block(s,v->x,v->y,v->z);
  if(id<YWHEAT||id>YPOTATO)goto bad;
  for(int j=0;j<s->ncrops;j++)if(s->crops[j].x==v->x&&s->crops[j].y==v->y&&s->crops[j].z==v->z)goto bad;
  s->crops[s->ncrops++]=(Crop){v->x,v->y,v->z,id,g->time+fmax(0,v->remaining)};
 }
 error="Нельзя восстановить один из предметов на земле";
 const LGDrop *dr=g->drops.data;
 for(size_t i=0;i<g->drops.len;i++){
  const LGDrop *v=&dr[i];
  if(!li_allowed_vec(d,v->pos)||v->pos.y>66.2||!isfinite(v->age)||v->age<0||v->age>300||v->age>g->time||
     !isfinite(v->vy)||v->vy< -18||v->vy>3||!v->item[0]||v->n<1)goto bad;
  LGStack st={.n=v->n,.dur=v->dur};memcpy(st.id,v->item,sizeof(st.id));
  NativeDrop *t=&s->drops[s->ndrops++];*t=(NativeDrop){.x=v->pos.x,.y=v->pos.y,.z=v->pos.z,.vy=v->vy,.born=g->time-v->age};
  if(!ni_stack(&st,&t->item))goto bad;
 }
 error="Дневник или поручение нельзя восстановить без потери данных";
 if(q->has_survey&&!ni_route(q->survey,&s->route))goto bad;
 const LGMark *mark=q->survey_log.data;
 for(size_t i=0;i<q->survey_log.len;i++)if(!ni_route(mark[i],&s->visited[s->nvisited++]))goto bad;
 if(!ni_order(s,q))goto bad;
 *out=s;return reply(msg,NULL);
bad:
 ni_dispose(s);return ni_fail(msg,error);
}

static inline int ni_prepare(const LIArchive *a,NIStage **out,char *msg){
 return a?ni_prepare_view(a,&a->game,0,out,msg):ni_fail(msg,"Архив не открыт");
}
/* The C bridge kept Go's validated edit records even when a frozen chunk
 * bypasses their overlay. Go's fieldMined checks that record's presence
 * separately from reading the visible block. */
static inline int ni_base_edit_recorded(const NIStage *s,int x,int y,int z){
 if(!s||y<1||y>=64)return 0;
 int cx=btr_div(x,16),cz=btr_div(z,16);
 if(cx< -128||cx>303||cz< -128||cz>127)return 0;
 uint32_t key=(lb_chunk_key(cx,cz)<<14)+(uint32_t)btr_index(x-cx*16,y,z-cz*16);
 size_t lo=0,hi=s->base.edit_count;
 while(lo<hi){size_t i=lo+(hi-lo)/2;if(s->base.edits[i].key<key)lo=i+1;else hi=i;}
 return lo<s->base.edit_count&&s->base.edits[lo].key==key;
}
/* Existing effective-overlay query for chest/harvest semantics, unchanged. */
static inline int ni_base_edited(const NIStage *s,int x,int y,int z){
 if(!s||lb_find_frozen(&s->base,btr_div(x,16),btr_div(z,16)))return 0;
 return ni_base_edit_recorded(s,x,y,z);
}
static inline void ni_seed_water(const NIStage *s){
 for(size_t i=0;i<s->base.edit_count&&wet_count<WQ;i++){
  LBEdit e=s->base.edits[i];
  if(e.block!=AIR&&!is_water(e.block))continue;
  int cx=(int)(e.key>>22)-128,cz=(int)(e.key>>14&255)-128,off=(int)(e.key&16383u);
  queue_water(cx*16+off%16,off/256,cz*16+off/16%16);
 }
}
/* Apply ONLY after the caller has initialized idle/ephemeral state, selected
 * a distinct save destination, and prepared a validated stage. Stage/base
 * and archive remain alive until close; parity_world's callbacks refer to it.
 * The backing archive contains old edits and frozen data; edit[] is only the
 * new Native delta. Save/reopen must carry both, never just VF-C-8 delta. */
static inline int ni_apply(NIStage *s){
 if(!s||on)return 0;
 parity_world=s->base.world;bpc_reset(&parity_cache);p=s->player;world_gen=2;
 parity_spawn_rng=1234567u;
 if(!s->with_delta){memset(edit_index,0,sizeof(edit_index));edit_count=0;}
 memcpy(containers,s->containers,(size_t)s->ncontainers*sizeof(*containers));container_count=s->ncontainers;station_idx=-1;
 memcpy(crops,s->crops,(size_t)s->ncrops*sizeof(*crops));ncrops=s->ncrops;
 memcpy(drops,s->drops,(size_t)s->ndrops*sizeof(*drops));drop_count=s->ndrops;
 airless=s->air_time;bandage_at=s->bandage_until;
 nd_runtime_reset();nd_progress=s->depths;
 depths.wins=nd_progress.defeated?7u:0;depths.prize=(unsigned)nd_progress.reward;
 depths.return_valid=(unsigned)nd_progress.has_back;depths.rx=nd_progress.back.x;depths.ry=nd_progress.back.y;depths.rz=nd_progress.back.z;
 route=s->route;explored_count=s->nvisited;memcpy(explored_marks,s->visited,(size_t)s->nvisited*sizeof(*explored_marks));
 field_solo.rev=s->order_rev;field_solo.id=s->order_id;field_solo.count=s->order_count;
 field_solo.ncells=s->order_cells;field_solo.claimed_day=s->order_day;field_solo.marks=s->order_marks;
 field_solo.supplies=s->order_supplies;field_solo.origin=s->order_origin;
 memcpy(field_solo.cell,s->order_points,(size_t)s->order_cells*sizeof(*field_solo.cell));
 parity_motion=(BPhPlayer){.pos={p.x,p.y,p.z},.crouch=s->crouched};parity_substep=parity_jump_pending=0;
 grounded=jump_was=0;mining_slot=-1;p.workbench=0;p.station=VS_NONE;
 reset_water();ni_seed_water(s);
 return 1;
}


/* V9 binary mutable delta and a separately published immutable .vfbase.
 * Hash is a non-cryptographic accidental mismatch check, not authentication. */
typedef struct {FILE *f;uint64_t hash,size;} NIStream;
typedef struct {uint32_t discover,harvest,rng;double yaw,pitch,hunger,regen,starve;} NI9Meta;
static LIArchive *ni_archive;
static NIStage *ni_stage;
static uint64_t ni_base_hash,ni_base_size;
static inline void ni_hash_bytes(NIStream *s,const uint8_t *v,size_t n){
 for(size_t i=0;i<n;i++)s->hash=(s->hash^v[i])*UINT64_C(1099511628211);
 s->size+=n;
}
static int ni_read_file(void *ctx,void *p,size_t n){
 NIStream *s=ctx;size_t got=fread(p,1,n,s->f);
 if(got)ni_hash_bytes(s,p,got);
 return ferror(s->f)?-1:(int)got;
}
static int ni_write_file(void *ctx,const void *p,size_t n){
 NIStream *s=ctx;size_t made=fwrite(p,1,n,s->f);
 if(made)ni_hash_bytes(s,p,made);
 return made==n;
}
static NIStream ni_stream(FILE *f){return (NIStream){f,UINT64_C(14695981039346656037),0};}
/* Fixed stage names and numeric error codes only; never paths,
   profile tokens or record bytes. Writes are owned by the SDL UI thread. */
static const char *ni_storage_stage;
static int ni_storage_errno;
static void ni_storage_clear(void){ni_storage_stage=NULL;ni_storage_errno=0;errno=0;}
static int ni_storage_code(void){
#ifdef _WIN32
 int code=(int)GetLastError();return code?code:(errno?errno:EIO);
#else
 return errno?errno:EIO;
#endif
}
static int ni_storage_fail(const char *stage,int code){
 if(!ni_storage_stage){ni_storage_stage=stage;ni_storage_errno=code?code:EIO;
  fprintf(stderr,"VF storage failure: %s/%d\n",ni_storage_stage,ni_storage_errno);}
 return 0;
}
void vf_storage_diagnostic(char *out,size_t capacity){
 if(out&&capacity){if(ni_storage_stage)snprintf(out,capacity,"%s/%d",ni_storage_stage,ni_storage_errno);else out[0]=0;}
}
static int ni_storage_reply(char *msg,const char *prefix){
 if(msg){char detail[48];vf_storage_diagnostic(detail,sizeof(detail));snprintf(msg,VF_TEXT,"%s (%s)",prefix,*detail?detail:"unknown");}
 return 0;
}
static int ni_sync_close(FILE *f){
 int ok=fflush(f)==0;
 if(!ok)ni_storage_fail("flush",ni_storage_code());
 else{
#ifdef _WIN32
  ok=_commit(_fileno(f))==0;
#else
  ok=fsync(fileno(f))==0;
#endif
  if(!ok)ni_storage_fail("file-sync",ni_storage_code());
 }
 if(fclose(f)!=0){ni_storage_fail("close",ni_storage_code());ok=0;}
 return ok;
}
typedef struct {
#ifdef _WIN32
 HANDLE hold[96];unsigned held;
#else
 int dirfd;
#endif
 char main[2100],base[2100],temp[2100],base_temp[2100];
} NIDest;
static void ni_guard_close(NIDest *d){
#ifdef _WIN32
 while(d->held)CloseHandle(d->hold[--d->held]);
#else
 if(d->dirfd>=0){close(d->dirfd);d->dirfd=-1;}
#endif
}
static int ni_finish_names(NIDest *d,const char *main){
 size_t n=strlen(main);
 if(!n||n>=sizeof(save_path)-12)return 0;
 const char *const tails[]={"",".vfbase",".vfnew",".vfbase.new"};
 char *const names[]={d->main,d->base,d->temp,d->base_temp};
 for(size_t i=0;i<4;i++){memcpy(names[i],main,n);memcpy(names[i]+n,tails[i],strlen(tails[i])+1);}
 return 1;
}
#ifdef _WIN32
static int ni_windows_name(const wchar_t *p,size_t n){
 if(!n||p[n-1]==L'.'||p[n-1]==L' ')return 0;
 wchar_t stem[8];size_t j=0;
 for(size_t i=0;i<n;i++){
  wchar_t c=p[i];
  if(c<32||c==L':'||c==L'*'||c==L'?'||c==L'|'||c==L'<'||c==L'>'||c==L'"')return 0;
 }
 while(j<n&&j<7&&p[j]!=L'.'){stem[j]=p[j];j++;}
 stem[j]=0;
 if(!_wcsicmp(stem,L"CON")||!_wcsicmp(stem,L"PRN")||!_wcsicmp(stem,L"AUX")||!_wcsicmp(stem,L"NUL"))return 0;
 if(j==4&&((!_wcsnicmp(stem,L"COM",3)||!_wcsnicmp(stem,L"LPT",3)))&&
    ((stem[3]>=L'0'&&stem[3]<=L'9')||stem[3]==0xb9||stem[3]==0xb2||stem[3]==0xb3))return 0;
 return 1;
}
#endif
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
static char ni_private_root[2048];
static int ni_private_fd=-1;
int vf_set_private_dir(const char *path){
 /* SDL obtains the directory from Android Context.getFilesDir(). Android
    may deny opening OS ancestors even as O_PATH, while permitting direct
    access to this app-owned directory. Pin that one directory instead. */
 if(!path||path[0]!='/'||ni_private_fd>=0)return 0;
 size_t len=strlen(path);
 while(len>1&&path[len-1]=='/')len--;
 if(len<2||len>=sizeof(ni_private_root)-1)return 0;
 for(size_t start=1;start<len;){
  size_t end=start;
  while(end<len&&path[end]!='/')end++;
  if(end==start||(end-start==1&&path[start]=='.')||
     (end-start==2&&path[start]=='.'&&path[start+1]=='.'))return 0;
  start=end+1;
 }
 char root[2048];memcpy(root,path,len);root[len]=0;
 int fd=open(root,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 if(fd<0)return 0;
 struct stat st;
 if(fstat(fd,&st)!=0||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()){
  close(fd);return 0;
 }
 memcpy(ni_private_root,root,len+1);ni_private_fd=fd;
 return 1;
}
static int ni_private_guard(const char *path,NIDest *d){
 d->dirfd=-1;
 if(!path){errno=EINVAL;return 0;}
 size_t len=strlen(ni_private_root);
 if(strncmp(path,ni_private_root,len)||path[len]!='/'){errno=EPERM;return 0;}
 const char *leaf=path+len+1;
 if(!*leaf||strchr(leaf,'/')||strchr(leaf,92)||!strcmp(leaf,".")||
    !strcmp(leaf,"..")||!ni_finish_names(d,leaf)){errno=EINVAL;return 0;}
 /* A new open-file description is essential: readdir must not advance
    the retained root directory offset. */
 d->dirfd=openat(ni_private_fd,".",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
 return d->dirfd>=0;
}
#endif
static int ni_guard(const char *path,NIDest *d){
 memset(d,0,sizeof(*d));
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
 if(ni_private_fd>=0)return ni_private_guard(path,d);
#endif
#ifdef _WIN32
 wchar_t requested[2100],pathbuf[2100];
 if(!path||!*path||MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,requested,2100)<=0)return 0;
 DWORD n=GetFullPathNameW(requested,2100,pathbuf,NULL);
 if(!n||n>=2100||pathbuf[1]!=L':'||pathbuf[2]!=0x5c||n<5)return 0;
 wchar_t *leaf=wcsrchr(pathbuf,0x5c);if(!leaf||leaf==pathbuf+2||!leaf[1])return 0;
 if(wcschr(pathbuf+2,L':')||wcschr(pathbuf+2,L'/'))return 0;
 wchar_t *component=pathbuf+3;
 for(wchar_t *p=pathbuf+3;;p++){
  if(*p!=0x5c&&*p!=0)continue;
  wchar_t end=*p;
  if(!ni_windows_name(component,(size_t)(p-component)))goto fail;
  component=p+1;
  if(!end)break;
  if(d->held>=sizeof(d->hold)/sizeof(*d->hold))goto fail;
  *p=0;
  if(!d->held&&(!_wcsicmp(pathbuf+3,L"Windows")||!_wcsicmp(pathbuf+3,L"Program Files")||
     !_wcsicmp(pathbuf+3,L"Program Files (x86)")||!_wcsicmp(pathbuf+3,L"ProgramData")||
     !_wcsicmp(pathbuf+3,L"System Volume Information")||!_wcsicmp(pathbuf+3,L"$Recycle.Bin")))goto fail;
  HANDLE h=CreateFileW(pathbuf,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
  *p=end;if(h==INVALID_HANDLE_VALUE)goto fail;
  d->hold[d->held++]=h;
  BY_HANDLE_FILE_INFORMATION info;
  if(!GetFileInformationByHandle(h,&info)||!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
     (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))goto fail;
 }
 char utf8[2100];
 if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,pathbuf,-1,utf8,2100,NULL,NULL)<=0||!ni_finish_names(d,utf8))goto fail;
 return 1;
#else
 d->dirfd=-1;
 if(!path||!*path||strlen(path)>=sizeof(save_path)-12)return 0;
 char full[2100];
 if(*path=='/')strcpy(full,path);
 else{
  if(!getcwd(full,sizeof(full)))return 0;
  size_t n=strlen(full),p=strlen(path);
  if(n+p+2>sizeof(full))return 0;
  full[n++]='/';memcpy(full+n,path,p+1);
 }
 d->dirfd=open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
 if(d->dirfd<0)return 0;
 char *q=full;unsigned depth=0;
 for(;;){
  while(*q=='/')q++;
  if(!*q)goto fail;
  char *end=strchr(q,'/');
  if(!end){
   if(!depth||!strcmp(q,".")||!strcmp(q,"..")||!ni_finish_names(d,q))goto fail;
   return 1;
  }
  *end=0;
  if(!strcmp(q,".."))goto fail;
  if(strcmp(q,".")){
   if(!depth){
    static const char *const denied[]={"bin","sbin","usr","etc","proc","sys","dev","boot","root","run","lib","lib64"};
    for(size_t i=0;i<sizeof(denied)/sizeof(*denied);i++)if(!strcmp(q,denied[i]))goto fail;
   }
   int flags=O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
#ifdef O_PATH
   /* Android's application sandbox permits traversal through ancestors such
      as /data but not listing them. An O_PATH descriptor does not request
      directory read access. The final writable parent remains O_RDONLY. */
   const char *tail=end+1;while(*tail=='/')tail++;
   if(strchr(tail,'/'))flags=O_PATH|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
#endif
   int next=openat(d->dirfd,q,flags);
   if(next<0)goto fail;
   struct stat st;if(fstat(next,&st)!=0||!S_ISDIR(st.st_mode)){close(next);goto fail;}
   close(d->dirfd);d->dirfd=next;depth++;
  }
  q=end+1;
 }
#endif
fail:
 ni_guard_close(d);return 0;
}
static int ni_remove_member(const NIDest *d,const char *path){
#ifdef _WIN32
 wchar_t p[2100];(void)d;
 return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,p,2100)>0&&DeleteFileW(p);
#else
 return unlinkat(d->dirfd,path,0)==0;
#endif
}
/* The destination has already changed atomically when this runs.
   Do not falsely report an unpublished write or invite a colliding retry. */
#ifndef _WIN32
static void ni_sync_published_dir(const NIDest *d){
 if(fsync(d->dirfd)!=0)fprintf(stderr,"VF storage warning: dir-sync/%d (published)\n",ni_storage_code());
}
#endif
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
/* Android 8 bionic allowlists renameat2, before the API 30 libc wrapper.
   Use the kernel ABI and Linux uapi RENAME_NOREPLACE=1. */
static int ni_rename_noreplace(const NIDest *d,const char *tmp,const char *dest){
#ifdef VF_TEST_RENAME_NOREPLACE
 return VF_TEST_RENAME_NOREPLACE(d->dirfd,tmp,d->dirfd,dest,1u);
#elif defined(SYS_renameat2)
 return (int)syscall(SYS_renameat2,d->dirfd,tmp,d->dirfd,dest,1u);
#else
 (void)d;(void)tmp;(void)dest;errno=ENOSYS;return -1;
#endif
}
#endif
static int ni_publish_new(const NIDest *d,const char *tmp,const char *dest){
#ifdef _WIN32
 wchar_t a[2100],b[2100];(void)d;
 int ok=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,tmp,-1,a,2100)>0&&
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,dest,-1,b,2100)>0&&MoveFileExW(a,b,MOVEFILE_WRITE_THROUGH)!=0;
 return ok?1:ni_storage_fail("publish",ni_storage_code());
#else
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
 if(ni_private_fd>=0){
  if(ni_rename_noreplace(d,tmp,dest)==0){ni_sync_published_dir(d);return 1;}
  int err=errno;
  /* Only unsupported kernel/filesystem may try the old hardlink route.
     Collision and all other errors fail closed, never rename-over. */
  if(err!=ENOSYS&&err!=EINVAL&&err!=EOPNOTSUPP)return ni_storage_fail("publish-rename",err);
 }
#endif
 if(linkat(d->dirfd,tmp,d->dirfd,dest,0)!=0)return ni_storage_fail("publish-link",ni_storage_code());
 if(unlinkat(d->dirfd,tmp,0)!=0)fprintf(stderr,"VF storage warning: temp-cleanup/%d (published)\n",ni_storage_code());
 ni_sync_published_dir(d);return 1;
#endif
}
static int ni_replace(const NIDest *d,const char *tmp,const char *dest){
#ifdef _WIN32
 wchar_t a[2100],b[2100];(void)d;
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,dest,-1,b,2100)<=0)return ni_storage_fail("replace-name",ni_storage_code());
 DWORD attrs=GetFileAttributesW(b);
 if(attrs==INVALID_FILE_ATTRIBUTES||attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))return ni_storage_fail("replace-type",ni_storage_code());
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,tmp,-1,a,2100)<=0||!MoveFileExW(a,b,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return ni_storage_fail("replace",ni_storage_code());
 return 1;
#else
 struct stat st;
 if(fstatat(d->dirfd,dest,&st,AT_SYMLINK_NOFOLLOW)!=0)return ni_storage_fail("replace-stat",ni_storage_code());
 if(!S_ISREG(st.st_mode))return ni_storage_fail("replace-type",EINVAL);
 if(renameat(d->dirfd,tmp,d->dirfd,dest)!=0)return ni_storage_fail("replace",ni_storage_code());
 ni_sync_published_dir(d);return 1;
#endif
}
static FILE *ni_member(const NIDest *d,const char *path,int creating){
#ifdef _WIN32
 wchar_t p[2100];(void)d;
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,p,2100)<=0)return NULL;
 HANDLE h=CreateFileW(p,creating?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ,NULL,creating?CREATE_NEW:OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 if(h==INVALID_HANDLE_VALUE)return NULL;
 BY_HANDLE_FILE_INFORMATION info;
 if(!GetFileInformationByHandle(h,&info)||GetFileType(h)!=FILE_TYPE_DISK||
    (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){CloseHandle(h);return NULL;}
 int fd=_open_osfhandle((intptr_t)h, (creating?_O_WRONLY:_O_RDONLY)|_O_BINARY);
 if(fd<0){CloseHandle(h);if(creating)ni_remove_member(d,path);return NULL;}
 FILE *f=_fdopen(fd,creating?"wb":"rb");
 if(!f){_close(fd);if(creating)ni_remove_member(d,path);}return f;
#else
 int flags=creating?(O_WRONLY|O_CREAT|O_EXCL):O_RDONLY;
 int fd=openat(d->dirfd,path,flags|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600);
 if(fd<0)return NULL;
 struct stat st;
 if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)){close(fd);if(creating)ni_remove_member(d,path);return NULL;}
 FILE *f=fdopen(fd,creating?"wb":"rb");
 if(!f){close(fd);if(creating)ni_remove_member(d,path);}return f;
#endif
}
static int ni_member_exists(const NIDest *d,const char *path){
#ifdef _WIN32
 wchar_t p[2100];(void)d;
 if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,p,2100)<=0)return 1;
 if(GetFileAttributesW(p)!=INVALID_FILE_ATTRIBUTES)return 1;
 return GetLastError()!=ERROR_FILE_NOT_FOUND;
#else
 struct stat st;
 return fstatat(d->dirfd,path,&st,AT_SYMLINK_NOFOLLOW)==0||errno!=ENOENT;
#endif
}
static int ni_load_go(const char *path,LGGame *g){
 if(!path||!*path)return 0;
 NIDest source;
 if(!ni_guard(path,&source))return 0;
 FILE *f=ni_member(&source,source.main,0);ni_guard_close(&source);if(!f)return 0;
 if(fseek(f,0,SEEK_END)!=0){fclose(f);return 0;}
 long n=ftell(f);
 if(n<1||n>128L*1024*1024||fseek(f,0,SEEK_SET)!=0){fclose(f);return 0;}
 char *raw=malloc((size_t)n);if(!raw){fclose(f);return 0;}
 int ok=fread(raw,1,(size_t)n,f)==(size_t)n&&fgetc(f)==EOF&&!ferror(f)&&lg_parse(raw,(size_t)n,g);
 free(raw);fclose(f);return ok;
}
static int ni_profile_cmp(const void *aa,const void *bb){
 const LGPlayer *a=aa,*b=bb;
 int name=strcmp(a->name,b->name);if(name)return name;
 if(a->pos.x!=b->pos.x)return a->pos.x>b->pos.x?1:-1;
 if(a->pos.y!=b->pos.y)return a->pos.y>b->pos.y?1:-1;
 if(a->pos.z!=b->pos.z)return a->pos.z>b->pos.z?1:-1;
 return 0;
}
static void ni_sort_profiles(LGGame *g){
 if(g->players.len>1)qsort(g->players.data,g->players.len,sizeof(LGPlayer),ni_profile_cmp);
}
int vf_list_import_profiles(const char *source,VFImportProfile *out,size_t capacity,char *msg){
 if(capacity&&!out){ni_fail(msg,"Куда записать список персонажей?");return -1;}
 LGGame g={0};
 if(!ni_load_go(source,&g)){ni_fail(msg,"Не удалось прочитать снимок мира Go");return -1;}
 ni_sort_profiles(&g);const LGPlayer *a=g.players.data;
 for(size_t i=0;i<g.players.len&&i<capacity;i++){
  out[i]=(VFImportProfile){.index=i,.x=a[i].pos.x,.y=a[i].pos.y,.z=a[i].pos.z,.hp=a[i].hp,.food=a[i].food};
  char *name=out[i].name;size_t len=strlen(a[i].name);
  for(size_t j=0;j<len;j++)name[j]=(unsigned char)a[i].name[j]<32||a[i].name[j]==127?' ':a[i].name[j];
  name[len]=0;
  for(int j=0;j<LG_SLOTS;j++)if(a[i].bag[j].n>0)out[i].used_slots++;
 }
 int count=(int)g.players.len;lg_dispose(&g);reply(msg,NULL);return count;
}
static void ni9_meta(LIRW *s,NI9Meta *m){
 li_u32(s,&m->discover);li_u32(s,&m->harvest);li_u32(s,&m->rng);
 li_real(s,&m->yaw);li_real(s,&m->pitch);
 li_real(s,&m->hunger);li_real(s,&m->regen);li_real(s,&m->starve);
 if(m->discover>15||fabs(m->yaw)>1e9||fabs(m->pitch)>1.56||m->hunger<0||m->hunger>=50||
    m->regen<0||m->regen>5||m->starve<0||m->starve>25)s->error=1;
}
static int ni9_wire(FILE *f,int writing,uint64_t hash,uint64_t size,LDWorld world,LGGame *mutable,NI9Meta *meta,int initial){
 NIStream stream=ni_stream(f);
 LIRW s={.ctx=&stream,.read=ni_read_file,.write=ni_write_file,.writing=writing};
 static const char magic[]="VF-C-9\n";char head[sizeof(magic)-1]={0};
 if(writing)memcpy(head,magic,sizeof(head));
 li_io(&s,head,sizeof(head));if(memcmp(head,magic,sizeof(head)))s.error=1;
 uint64_t a=hash,b=size;li_uint(&s,&a,8);li_uint(&s,&b,8);
 if(a!=hash||b!=size||!b||b>LI_MAX_BYTES)s.error=1;
 ni9_meta(&s,meta);
 size_t count=writing&&!initial?edit_count:0;
 li_count(&s,&count,EDITMAX);
 LDFort fort=ld_fort(world);
 for(size_t i=0;i<count&&!s.error;i++){
  Edit e=writing?edit[i]:(Edit){0};
  li_i32(&s,&e.x);li_i32(&s,&e.y);li_i32(&s,&e.z);li_u8(&s,&e.b);
  if(!lb_valid_edit(world,fort,(LVFEdit){e.x,e.y,e.z,e.b})){s.error=1;break;}
  if(!writing){
   unsigned k=address(e.x,e.y,e.z);
   if(edit_index[k]){s.error=1;break;}
   edit[edit_count]=e;edit_index[k]=++edit_count;
  }
 }
 li_real(&s,&mutable->time);
 if(!writing&&!s.error){
  mutable->players.data=li_records(&s,1,sizeof(LGPlayer));
  if(mutable->players.data)mutable->players.len=1;
 }
 if(mutable->players.len!=1||!mutable->players.data)s.error=1;
 if(!s.error)li_profile(&s,mutable->players.data,world);
 li_landmarks(&s,mutable,world);
 /* Optional bounded trailer preserves V9 saves without any quest. */
 if(s.error)return 0;
 LGPlayer *profile=mutable->players.data;
 LGQuest *q=&profile->quest;
 const char tag[]="VQST1";char got[sizeof(tag)-1]={0};
 if(writing&&profile->has_quest){
  memcpy(got,tag,sizeof(got));li_io(&s,got,sizeof(got));
  li_i32(&s,&q->role);li_i32(&s,&q->x);li_i32(&s,&q->z);li_i32(&s,&q->claimed_day);li_i32(&s,&q->completed);
 }else if(!writing){
  int n=ni_read_file(&stream,got,1);
  if(n<0||ferror(f))return 0;
  if(n==1){
   li_io(&s,got+1,sizeof(got)-1);if(memcmp(got,tag,sizeof(got)))return 0;
   profile->has_quest=1;
   li_i32(&s,&q->role);li_i32(&s,&q->x);li_i32(&s,&q->z);li_i32(&s,&q->claimed_day);li_i32(&s,&q->completed);
   uint8_t trailing;if(ni_read_file(&stream,&trailing,1)!=0||ferror(f))return 0;
  }
 }
 if(profile->has_quest&&!vf_quest_saved_valid((VFQuestSave){q->role,q->x,q->z,q->claimed_day,q->completed},
    quest_day_at(mutable->time)))return 0;
 if(s.error)return 0;
 return 1;
}
static void ni9_release(void){
 if(ni_stage){
  parity_setup(p.seed);ni_dispose(ni_stage);ni_stage=NULL;
 }
 if(ni_archive){li_dispose(ni_archive);free(ni_archive);ni_archive=NULL;}
 ni_base_hash=ni_base_size=0;
}
/* Called after the normal idle reset, not from the ordinary V1–V8 loader. */
static int ni9_open(const char *path,char *msg){
 NIDest files;
 if(!ni_guard(path,&files))return ni_fail(msg,"Импортированный мир должен быть в обычной папке без ссылок");
 LIArchive *archive=calloc(1,sizeof(*archive));if(!archive){ni_guard_close(&files);return ni_fail(msg,"Не хватило памяти");}
 LGGame mutable={0};NIStage *stage=NULL;NI9Meta meta={0};
 FILE *f=ni_member(&files,files.base,0);
 const char *error="Не удалось открыть неизменяемую основу импортированного мира";
 if(!f)goto fail;
 NIStream in=ni_stream(f);
 int ok=li_import_stream(ni_read_file,&in,archive);if(fclose(f)!=0)ok=0;
 if(!ok)goto fail;
 error="Изменения мира несовместимы с основой или повреждены; файлы не изменены";
 f=ni_member(&files,files.main,0);if(!f)goto fail;
 LDWorld d={archive->game.world.seed,archive->game.world.depths_layout==1};
 ok=ni9_wire(f,0,in.hash,in.size,d,&mutable,&meta,0);if(fclose(f)!=0)ok=0;
 if(!ok)goto fail;
 if(!ni_prepare_view(archive,&mutable,1,&stage,msg)){error=NULL;goto fail;}
 if(!ni_apply(stage))goto fail;
 ni_stage=stage;ni_archive=archive;ni_base_hash=in.hash;ni_base_size=in.size;
 discover=meta.discover;harvest_count=meta.harvest;parity_spawn_rng=meta.rng;
 hunger=meta.hunger;regen=meta.regen;starve=meta.starve;
 last.yaw=(float)meta.yaw;last.pitch=(float)meta.pitch;
 p.forced_yaw=meta.yaw;p.forced_pitch=meta.pitch;p.view_seq=1;
 LGPlayer *q=mutable.players.data;
 if(q->has_quest)village_quest=(VFQuestSave){q->quest.role,q->quest.x,q->quest.z,q->quest.claimed_day,q->quest.completed};
 restore_water();lg_dispose(&mutable);ni_guard_close(&files);
 return reply(msg,NULL);
fail:
 ni_dispose(stage);li_dispose(archive);free(archive);lg_dispose(&mutable);ni_guard_close(&files);
 memset(edit_index,0,sizeof(edit_index));edit_count=0;
 return error?ni_fail(msg,error):0;
}
static LGStack ni9_stack(VFStack v){
 LGStack s={0};if(v.count){memcpy(s.id,v.id,sizeof(v.id));s.n=v.count;s.dur=v.durability;}return s;
}
static LGMark ni9_mark(Place a){
 LGMark m={.x=a.x,.y=a.y,.z=a.z};
 strcpy(m.kind,a.kind==GEOOBS?"station":a.kind==NL_CAMP?"camp":"village");return m;
}
/* Before encoding, capture only the runtime fields represented by V9. */
static int ni9_capture(LGGame *g){
 LGPlayer *profile=calloc(1,sizeof(*profile));if(!profile)return 0;
 g->players=(LGList){profile,1};g->time=p.time;
 memcpy(profile->name,ni_stage->display_name,sizeof(profile->name));
 profile->pos=(LGVec){p.x,p.y,p.z};profile->hp=p.hp;profile->food=p.food;
 profile->oxygen=fmax(0,20*(1-airless/12));profile->bandage_wait=fmax(0,bandage_at-p.time);
 profile->survival=(LGSurvival){.version=1,.sheltered=p.sheltered,.wood=(p.survival_flags&1)!=0,
  .bench=(p.survival_flags&2)!=0,.pick=(p.survival_flags&4)!=0,.fire=(p.survival_flags&8)!=0,.iron=(p.survival_flags&16)!=0,.deaths=p.deaths};
 for(int j=0;j<VF_SLOTS;j++)profile->bag[j]=ni9_stack(p.bag[j]);
 NDProgress d=nd_progress;
 if(d.visited||d.has_back||d.ready||d.defeated||d.reward||d.discovered){
  BTPos cp=nd_checkpoint(parity_depth_world());profile->has_depths=1;
  profile->depths=(LGDepths){.visited=d.visited,.has_return=d.has_back,.warden_ready=d.ready,
   .warden_defeated=d.defeated,.reward_claimed=d.reward,.fortress_discovered=d.discovered,
   .has_checkpoint=d.discovered,.gate_return={d.back.x,d.back.y,d.back.z},.return_yaw=d.yaw,
   .fortress_checkpoint={cp.x,cp.y,cp.z}};
 }
 if(route.valid){profile->has_survey=1;profile->survey=ni9_mark(route);}
 if(explored_count){
  LGMark *m=calloc((size_t)explored_count,sizeof(*m));if(!m)return 0;
  profile->survey_log=(LGList){m,(size_t)explored_count};for(int j=0;j<explored_count;j++)m[j]=ni9_mark(explored_marks[j]);
 }
 profile->has_quest=quest_nonempty(village_quest);
 profile->quest=(LGQuest){village_quest.role,village_quest.x,village_quest.z,village_quest.claimed_day,village_quest.completed};
 profile->has_orders=1;profile->orders=(LGOrders){.rev=field_solo.rev,.count=field_solo.count,.marks=field_solo.marks,
  .claimed_day=field_solo.claimed_day,.first_supply=field_solo.supplies,
  .origin={field_solo.origin.x,field_solo.origin.y,field_solo.origin.z}};
 snprintf(profile->orders.id,sizeof(profile->orders.id),"%s",vf_field_id(field_solo.id));
 if(field_solo.ncells){
  LGPos *cells=calloc((size_t)field_solo.ncells,sizeof(*cells));if(!cells)return 0;
  profile->orders.cells=(LGList){cells,(size_t)field_solo.ncells};
  for(int j=0;j<field_solo.ncells;j++)cells[j]=(LGPos){field_solo.cell[j].x,field_solo.cell[j].y,field_solo.cell[j].z};
 }
 size_t n_chest=0,n_kiln=0;
 for(int j=0;j<container_count;j++)if(containers[j].b==CHEST)n_chest++;else n_kiln++;
 if(n_chest){g->chests.data=calloc(n_chest,sizeof(LGChest));if(!g->chests.data)return 0;}
 if(n_kiln){g->kilns.data=calloc(n_kiln,sizeof(LGKiln));if(!g->kilns.data)return 0;}
 for(int j=0;j<container_count;j++){
  const Container *c=&containers[j];
  if(c->b==CHEST){
   LGChest *a=(LGChest *)g->chests.data+g->chests.len++;a->x=c->x;a->y=c->y;a->z=c->z;
   for(int k=0;k<27;k++)a->bag[k]=ni9_stack(c->bag[k]);
  }else{
   LGKiln *a=(LGKiln *)g->kilns.data+g->kilns.len++;
   *a=(LGKiln){.x=c->x,.y=c->y,.z=c->z,.burn=c->fuel,.progress=c->progress,.input=ni9_stack(c->bag[0]),.fuel=ni9_stack(c->bag[1]),.output=ni9_stack(c->bag[2])};
  }
 }
 if(ncrops){
  LGCrop *a=calloc((size_t)ncrops,sizeof(*a));if(!a)return 0;
  g->crops=(LGList){a,(size_t)ncrops};
  for(int j=0;j<ncrops;j++)a[j]=(LGCrop){crops[j].x,crops[j].y,crops[j].z,fmax(0,crops[j].grows-p.time)};
 }
 if(drop_count){
  LGDrop *a=calloc((size_t)drop_count,sizeof(*a));if(!a)return 0;
  g->drops=(LGList){a,(size_t)drop_count};
  for(int j=0;j<drop_count;j++){
   NativeDrop v=drops[j];a[j]=(LGDrop){.n=v.item.count,.dur=v.item.durability,.pos={v.x,v.y,v.z},.vy=v.vy,.age=fmax(0,p.time-v.born)};
   memcpy(a[j].item,v.item.id,sizeof(v.item.id));
  }
 }
 return 1;
}
static int ni_check_base(const NIDest *files,uint64_t hash,uint64_t size){
 FILE *f=ni_member(files,files->base,0);if(!f)return 0;
 NIStream check=ni_stream(f);uint8_t scratch[32768];int count;
 while(check.size<=size&&(count=ni_read_file(&check,scratch,sizeof(scratch)))>0){}
 int ok=!ferror(f)&&feof(f)&&check.size==size&&check.hash==hash;
 if(fclose(f)!=0)ok=0;
 return ok;
}
static int ni9_save(char *msg){
 NIDest files;if(!ni_guard(save_path,&files)){ni_storage_fail("dir",ni_storage_code());return ni_storage_reply(msg,"Не удалось открыть папку импортированного мира");}
 if(!ni_check_base(&files,ni_base_hash,ni_base_size)){ni_guard_close(&files);return ni_fail(msg,"Основа мира изменилась или недоступна. Предыдущее сохранение не изменено");}
 LGGame g={0};if(!ni9_capture(&g)){lg_dispose(&g);ni_guard_close(&files);return ni_fail(msg,"Не удалось собрать изменения мира");}
 /* Verify output can be opened against its effective terrain before commit. */
 NIStage *trial=NULL;
 if(!ni_prepare_view(ni_archive,&g,1,&trial,msg)){lg_dispose(&g);ni_guard_close(&files);return 0;}
 ni_dispose(trial);
 FILE *f=ni_member(&files,files.temp,1);if(!f){ni_storage_fail("temp",ni_storage_code());lg_dispose(&g);ni_guard_close(&files);return ni_storage_reply(msg,"Не удалось создать временный файл");}
 NI9Meta m={discover,harvest_count,parity_spawn_rng,last.yaw,last.pitch,hunger,regen,starve};
 int ok=ni9_wire(f,1,ni_base_hash,ni_base_size,parity_depth_world(),&g,&m,0);
 if(!ok)ni_storage_fail("write",ni_storage_code());
 if(!ni_sync_close(f))ok=0;
 lg_dispose(&g);
 if(ok)ok=ni_replace(&files,files.temp,files.main);
 if(!ok)ni_remove_member(&files,files.temp);
 ni_guard_close(&files);
 return ok?reply(msg,NULL):ni_storage_reply(msg,"Не удалось сохранить изменения. Старый файл не изменён");
}
int vf_import_go(const char *source,const char *dest,size_t selected,char *msg){
 ni_storage_clear();
 if(on)return ni_fail(msg,"Сначала закрой открытый мир");
 NIDest files;
 if(!ni_guard(dest,&files))return ni_fail(msg,"Выбери обычную папку для нового мира, без системных путей и ссылок");
 if(ni_member_exists(&files,files.main)||ni_member_exists(&files,files.base)){
  ni_guard_close(&files);return ni_fail(msg,"Для импорта нужен новый путь без существующего мира");
 }
 LGGame g={0};LIArchive a={0};NIStage *stage=NULL;int own_base_temp=0,own_temp=0;
 const char *error="Не удалось прочитать снимок мира Go";
 if(!ni_load_go(source,&g))goto fail;
 ni_sort_profiles(&g);
 error="Выбери персонажа из списка";
 if(selected>=g.players.len)goto fail;
 /* Equal display name + same position are intentionally indistinguishable
    without using Go credentials; do not guess which duplicate to import. */
 const LGPlayer *v=g.players.data;
 if((selected&&ni_profile_cmp(&v[selected-1],&v[selected])==0)||
    (selected+1<g.players.len&&ni_profile_cmp(&v[selected],&v[selected+1])==0)){
  error="Два персонажа неразличимы по имени и позиции; импорт остановлен";goto fail;
 }
 error="Не удалось создать новый временный файл основы";
 FILE *f=ni_member(&files,files.base_temp,1);if(!f)goto fail;
 own_base_temp=1;NIStream out=ni_stream(f);
 int ok=li_export_stream(ni_write_file,&out,&g,selected);
 if(!ni_sync_close(f))ok=0;
 if(!ok){error="Снимок не поддерживается или его не удалось записать";goto fail;}
 int has_quest=v[selected].has_quest;LGQuest imported_quest=v[selected].quest;
 if(has_quest&&!vf_quest_saved_valid((VFQuestSave){imported_quest.role,imported_quest.x,imported_quest.z,imported_quest.claimed_day,imported_quest.completed},
    quest_day_at(g.time))){error="Поручение жителя повреждено";goto fail;}
 /* The normalized backing now contains exactly the chosen profile. Do not
    keep a second full parsed world in memory while verifying its round trip. */
 lg_dispose(&g);
 f=ni_member(&files,files.base_temp,0);if(!f)goto fail;
 NIStream back=ni_stream(f);
 ok=li_import_stream(ni_read_file,&back,&a);
 if(fclose(f)!=0)ok=0;
 if(!ok||back.hash!=out.hash||back.size!=out.size){error="Проверка временной основы не прошла";goto fail;}
 if(!ni_prepare(&a,&stage,msg)){error=NULL;goto fail;}
 f=ni_member(&files,files.temp,1);if(!f){error="Не удалось создать временный файл изменений";goto fail;}
 own_temp=1;NI9Meta m={.rng=1234567u};
 LGPlayer *q=a.game.players.data;q->has_quest=has_quest;q->quest=imported_quest;
 ok=ni9_wire(f,1,out.hash,out.size,ni_realm(&stage->base.world),&a.game,&m,1);
 if(!ni_sync_close(f))ok=0;
 if(!ok){error="Не удалось подготовить начальные изменения мира";goto fail;}
 if(ni_member_exists(&files,files.main)||!ni_publish_new(&files,files.base_temp,files.base)){error="Путь уже занят. Ничего не перезаписано";goto fail;}
 own_base_temp=0;
 if(!ni_publish_new(&files,files.temp,files.main)){error="Не удалось завершить импорт. Основа сохранена отдельно; существующие файлы не перезаписаны";goto fail;}
 own_temp=0;
 ni_dispose(stage);li_dispose(&a);lg_dispose(&g);ni_guard_close(&files);return reply(msg,NULL);
fail:
 if(own_temp)ni_remove_member(&files,files.temp);
 if(own_base_temp)ni_remove_member(&files,files.base_temp);
 /* Never unlink a published path: another process may have changed it. A
    rare post-base failure intentionally leaves an orphan for inspection. */
 ni_dispose(stage);li_dispose(&a);lg_dispose(&g);ni_guard_close(&files);
 return error?ni_fail(msg,error):0;
}
#endif /* VF_NATIVE_IMPORT_STAGE_INC */
