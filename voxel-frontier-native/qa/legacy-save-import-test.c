#include "legacy-save-import-portable.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
typedef struct {const uint8_t *p;size_t n,at;} ReadBuffer;
static int get(void *ctx,void *p,size_t n){
 ReadBuffer *v=ctx;
 if(n>v->n-v->at)n=v->n-v->at;
 memcpy(p,v->p+v->at,n);v->at+=n;return (int)n;
}
static int read_FILE(void *ctx,void *p,size_t n){
 FILE *f=ctx;size_t got=fread(p,1,n,f);return ferror(f)?-1:(int)got;
}
static int write_FILE(void *ctx,const void *p,size_t n){return fwrite(p,1,n,ctx)==n;}
static int reject_io(void *ctx,const void *p,size_t n){(void)ctx;(void)p;(void)n;return 0;}
static FILE *at(const char *dir,const char *name,const char *ext){
 char path[512];int n=snprintf(path,sizeof(path),"%s/%s.%s",dir,name,ext);
 assert(n>0&&(size_t)n<sizeof(path));FILE *f=fopen(path,"rb");assert(f);return f;
}
static uint8_t *slurp(FILE *f,size_t *n){
 assert(!fseek(f,0,SEEK_END));long end=ftell(f);assert(end>0&&!fseek(f,0,SEEK_SET));
 uint8_t *p=malloc((size_t)end+1);assert(p);
 *n=fread(p,1,(size_t)end,f);assert(*n==(size_t)end&&!ferror(f));return p;
}
static void validate_no_string(const uint8_t *p,size_t n,const char *keyword){
 size_t k=strlen(keyword);
 for(size_t i=0;i+k<=n;i++)assert(memcmp(p+i,keyword,k));
}
static void reject(const uint8_t *p,size_t n){
 LIArchive a={.game.time=-42};
 ReadBuffer v={p,n,0};assert(!li_import_stream(get,&v,&a)&&a.game.time==-42&&!a.game.players.data);
}
static uint64_t hash_chunk(const uint8_t *p){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<16384;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
static int compare_to_go(const char *dir,const char *name,LBBridge *b){
 FILE *f=at(dir,name,"txt");char line[256];int count=0;
 while(fgets(line,sizeof(line),f)){
  if(line[0]!='C')continue;
  int x,z,kind;uint64_t h;assert(sscanf(line,"C %d %d %d %" SCNx64,&x,&z,&kind,&h)==4);
  uint8_t chunk[16384];memset(chunk,0xff,sizeof(chunk));
  assert(bp_chunk(&b->world,x,z,chunk)==kind);
  if(kind)assert(hash_chunk(chunk)==h);else for(size_t i=0;i<sizeof(chunk);i++)assert(chunk[i]==255);
  count+=kind!=0;
 }
 fclose(f);return count;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 const char *sources[]={"detailed","history","pinned","marked","upgrade14","upgrade13"};
 int chunks=0;
 for(size_t i=0;i<sizeof(sources)/sizeof(*sources);i++){
  const char *dir=argv[i<3?1:2],*name=sources[i];
  FILE *original=at(dir,name,"json");size_t len=0;uint8_t *raw=slurp(original,&len);
  LGGame go={0};assert(lg_parse((const char *)raw,len,&go));
  assert(go.players.len>0);
  LGPlayer *p=go.players.data;
  const char *excluded="OnlyOtherProfile";
  if(go.players.len>1)strcpy(p[0].name,excluded);
  size_t selected=go.players.len>1?1:0;
  FILE *stage=tmpfile();assert(stage);
  assert(!li_export_stream(write_FILE,stage,&go,go.players.len)&&ftell(stage)==0);
  assert(!li_export_stream(reject_io,NULL,&go,selected));
  LGPlayer *choice=p+selected;double before_hp=choice->hp;choice->hp=1000;
  assert(!li_export_stream(write_FILE,stage,&go,selected)&&ftell(stage)==0);choice->hp=before_hp;
  assert(li_export_stream(write_FILE,stage,&go,selected));
  size_t saved_n=0;uint8_t *saved=slurp(stage,&saved_n);
  validate_no_string(saved,saved_n,"fake-profile-do-not-retain");
  validate_no_string(saved,saved_n,"synthetic-item");
  validate_no_string(saved,saved_n,"synthetic-");
  if(go.players.len>1)validate_no_string(saved,saved_n,excluded);
  assert(!fseek(stage,0,SEEK_SET));
  LIArchive a={0};assert(li_import_stream(read_FILE,stage,&a));fclose(stage);
  assert(a.game.players.len==1&&a.game.world.seed==go.world.seed&&a.game.world.gen==14&&a.game.time==go.time);
  assert(lg_depths_layout(&a.game)==lg_depths_layout(&go));
  LGPlayer *one=a.game.players.data;
  assert(!strcmp(one->name,choice->name)&&one->pos.x==choice->pos.x&&one->food==choice->food&&one->hp==choice->hp);
  assert(!one->pvp&&!one->critical&&!one->crouching&&one->has_depths==choice->has_depths);
  if(i<3){
   const LGDrop *drop=a.game.drops.data;const LGKiln *kiln=a.game.kilns.data;
   assert(a.game.drops.len==1&&!drop->id[0]&&!strcmp(drop->item,"stone_pick")&&drop->dur==44);
   assert(a.game.kilns.len==1&&kiln->progress==7.875&&kiln->input.n==6);
   assert(!strcmp(one->bag[0].id,"iron_pick")&&one->bag[0].dur==147&&one->has_orders&&one->orders.rev==UINT64_MAX&&one->survey_log.len==2);
  }
  fclose(original);
  original=at(dir,name,"json");size_t after_n=0;uint8_t *after=slurp(original,&after_n);
  assert(after_n==len&&!memcmp(raw,after,len));fclose(original);free(after);free(raw);
  FILE *again=tmpfile();assert(again&&li_reexport_stream(write_FILE,again,&a));
  size_t again_n;uint8_t *repeat=slurp(again,&again_n);
  assert(saved_n==again_n&&!memcmp(saved,repeat,saved_n));fclose(again);free(repeat);
  LBBridge b={0};assert(li_build(&a,&b));
  if(i>=3)chunks+=compare_to_go(dir,name,&b);
  /* Input and output never share a stream; malformed archive cannot modify out. */
  reject(saved,saved_n-1);reject(saved,0);
  for(size_t n=2;n<saved_n;n+=saved_n/13)reject(saved,n);
  uint8_t version=saved[8];saved[8]=0xff;reject(saved,saved_n);saved[8]=version;
  uint8_t flags=saved[16];saved[16]=128;reject(saved,saved_n);saved[16]=flags;
  saved[saved_n]=0;reject(saved,saved_n+1);
  lb_dispose(&b);li_dispose(&a);lg_dispose(&go);free(saved);
 }
 assert(chunks>1000);
 printf("Offline import archive v1: six deterministic no-write-source round trips, one profile each, %d full chunks still match Go.\n",chunks);
}
