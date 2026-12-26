/* Read-only extraction of the terrain portion of Go DiskWorld backed by
 * caller-provided bytes. No I/O, account state access or native migration. */
#ifndef VF_LEGACY_SAVE_BROWSER_H
#define VF_LEGACY_SAVE_BROWSER_H
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { LVF_FROZEN_BYTES=16384,LVF_MAX_FROZEN=4096,LVF_MAX_EDITS=2000000 };
enum { LVF_RAW_WORLD,LVF_GAME_WORLD };
typedef struct {int x,y,z;uint8_t block;} LVFEdit;
typedef struct {int x,z;uint8_t data[LVF_FROZEN_BYTES];} LVFFrozen;
typedef struct {int x,z,value;} LVFMarker;
typedef struct {LVFMarker *data;size_t count;} LVFMarkerList;
typedef struct {int x,y,z,legacy,layout;char biome[24];} LVFVillage;
enum { LVF_SURVEY_VETO,LVF_LEGACY_STATION,LVF_EXPEDITION,LVF_RAMP,LVF_HARBOR,
       LVF_V7,LVF_V8,LVF_V9,LVF_V10,LVF_V11,LVF_MARK_TYPE_COUNT };

typedef struct {
 uint32_t seed;int gen,spruce,cave_layout,depths_layout,survey_redesign,ramp_patch;
 size_t edit_count,frozen_count;
 LVFEdit *edits;LVFFrozen *frozen;
 LVFVillage *villages;size_t village_count;LVFMarkerList marks[LVF_MARK_TYPE_COUNT];
 int other_terrain_fields; /* Retained by original JSON, not imported here. */
} LVFWorld;
typedef struct {const char *p,*end;int err;size_t allocated;} LVFReader;
typedef struct {const char *p;size_t n;int escape;} LVFStr;

static inline void lvf_dispose(LVFWorld *w){
 free(w->edits);free(w->frozen);free(w->villages);
 for(unsigned i=0;i<LVF_MARK_TYPE_COUNT;i++)free(w->marks[i].data);
 *w=(LVFWorld){0};
}
static inline void lvf_ws(LVFReader *r){
 while(r->p<r->end&&(*r->p==' '||*r->p=='\n'||*r->p=='\r'||*r->p=='\t'))r->p++;
}
static inline int lvf_take(LVFReader *r,char c){
 lvf_ws(r);if(r->p==r->end||*r->p!=c)return 0;
 r->p++;return 1;
}
static inline int lvf_need(LVFReader *r,char c){
 if(!lvf_take(r,c))r->err=1;
 return !r->err;
}
static inline int lvf_literal(LVFReader *r,const char *want){
 lvf_ws(r);size_t n=strlen(want);
 if((size_t)(r->end-r->p)<n||memcmp(r->p,want,n))return 0;
 r->p+=n;return 1;
}
static inline int lvf_hex(int c){
 return (c>='0'&&c<='9')||(c>='A'&&c<='F')||(c>='a'&&c<='f');
}
static inline LVFStr lvf_str(LVFReader *r){
 if(!lvf_need(r,'"'))return (LVFStr){0};
 LVFStr s={r->p,0,0};
 while(r->p<r->end&&!r->err){
  const char *at=r->p;unsigned char c=(unsigned char)*r->p++;
  if(c=='"'){s.n=(size_t)(at-s.p);return s;}
  if(c<32){r->err=1;break;}
  if(c=='\\'){
   s.escape=1;
   if(r->p==r->end){r->err=1;break;}
   char x=*r->p++;
   if(x=='u'){
    for(int i=0;i<4;i++){if(r->p==r->end||!lvf_hex(*r->p)){r->err=1;break;}r->p++;}
   }else if(!x||!strchr("\"\\/bfnrt",x))r->err=1;
  }else if(c>=128){
   unsigned n=c>=0xf0&&c<=0xf4?3:c>=0xe0&&c<=0xef?2:c>=0xc2&&c<=0xdf?1:0;
   if(!n||(size_t)(r->end-r->p)<n){r->err=1;break;}
   unsigned char a=(unsigned char)*r->p;
   if((c==0xe0&&a<0xa0)||(c==0xed&&a>=0xa0)||(c==0xf0&&a<0x90)||(c==0xf4&&a>=0x90)){r->err=1;break;}
   for(unsigned i=0;i<n;i++){if(((unsigned char)*r->p&0xc0)!=0x80){r->err=1;break;}r->p++;}
  }
 }
 r->err=1;return s;
}
static inline int lvf_name(LVFStr s,const char *name){
 size_t n=strlen(name);return !s.escape&&s.n==n&&!memcmp(s.p,name,n);
}
static inline int lvf_digit(LVFReader *r){return r->p<r->end&&*r->p>='0'&&*r->p<='9';}
static inline LVFStr lvf_number(LVFReader *r){
 lvf_ws(r);LVFStr s={r->p,0,0};
 if(r->p<r->end&&*r->p=='-')r->p++;
 if(!lvf_digit(r)){r->err=1;return s;}
 if(*r->p=='0')r->p++;else while(lvf_digit(r))r->p++;
 if(r->p<r->end&&*r->p=='.'){
  s.escape=1;r->p++;if(!lvf_digit(r))r->err=1;
  while(lvf_digit(r))r->p++;
 }
 if(r->p<r->end&&(*r->p=='e'||*r->p=='E')){
  s.escape=1;r->p++;if(r->p<r->end&&(*r->p=='+'||*r->p=='-'))r->p++;
  if(!lvf_digit(r))r->err=1;
  while(lvf_digit(r))r->p++;
 }
 s.n=(size_t)(r->p-s.p);return s;
}
static inline int64_t lvf_int(LVFReader *r,int64_t low,int64_t high){
 LVFStr s=lvf_number(r);
 if(r->err||s.escape||!s.n||s.n>11){r->err=1;return 0;}
 size_t i=s.p[0]=='-';int64_t v=0;
 for(size_t j=i;j<s.n;j++)v=10*v+s.p[j]-'0';
 if(i)v=-v;
 if(v<low||v>high){r->err=1;return 0;}
 return v;
}
static inline int lvf_bool(LVFReader *r){
 if(lvf_literal(r,"true"))return 1;
 if(!lvf_literal(r,"false"))r->err=1;
 return 0;
}
static inline void lvf_skip(LVFReader *r,int depth){
 if(r->err)return;
 if(depth>=48){r->err=1;return;}
 if(lvf_take(r,'{')){
  if(lvf_take(r,'}'))return;
  do{(void)lvf_str(r);if(lvf_need(r,':'))lvf_skip(r,depth+1);}
  while(!r->err&&lvf_take(r,','));
  lvf_need(r,'}');return;
 }
 if(lvf_take(r,'[')){
  if(lvf_take(r,']'))return;
  do{lvf_skip(r,depth+1);}while(!r->err&&lvf_take(r,','));
  lvf_need(r,']');return;
 }
 lvf_ws(r);
 if(r->p<r->end&&*r->p=='"'){(void)lvf_str(r);return;}
 if(lvf_literal(r,"true")||lvf_literal(r,"false")||lvf_literal(r,"null"))return;
 (void)lvf_number(r);
}
static inline int lvf_six(int c){
 if(c>='A'&&c<='Z')return c-'A';
 if(c>='a'&&c<='z')return c-'a'+26;
 if(c>='0'&&c<='9')return c-'0'+52;
 return c=='+'?62:c=='/'?63:-1;
}
static inline int lvf_decode(LVFStr s,uint8_t *dest){
 /* Go encoding/json marshals []byte into padded standard base64. */
 const size_t n=LVF_FROZEN_BYTES,m=4*((n+2)/3);
 if(s.escape||s.n!=m||s.p[m-1]!='='||s.p[m-2]!='=')return 0;
 size_t k=0,i=0;
 for(;i+4<m;i+=4){
  int a=lvf_six(s.p[i]),b=lvf_six(s.p[i+1]),c=lvf_six(s.p[i+2]),d=lvf_six(s.p[i+3]);
  if(a<0||b<0||c<0||d<0)return 0;
  dest[k++]=(uint8_t)((a<<2)|(b>>4));dest[k++]=(uint8_t)((b<<4)|(c>>2));dest[k++]=(uint8_t)((c<<6)|d);
 }
 int a=lvf_six(s.p[i]),b=lvf_six(s.p[i+1]);
 if(a<0||b<0||(b&15)||k+1!=n)return 0;
 dest[k]=(uint8_t)((a<<2)|(b>>4));return 1;
}
static inline int lvf_mark(LVFReader *r,unsigned *seen,unsigned flag){
 if(*seen&flag)r->err=1;
 *seen|=flag;return !r->err;
}
static inline void lvf_edit(LVFReader *r,LVFEdit *e){
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"x")){if(lvf_mark(r,&fields,1))e->x=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"y")){if(lvf_mark(r,&fields,2))e->y=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"z")){if(lvf_mark(r,&fields,4))e->z=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"block")){if(lvf_mark(r,&fields,8))e->block=(uint8_t)lvf_int(r,0,255);}
  else lvf_skip(r,0);
 }while(!r->err&&lvf_take(r,','));
 if(fields!=15)r->err=1;
 lvf_need(r,'}');
}
static inline void lvf_frozen(LVFReader *r,LVFFrozen *c){
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"x")){if(lvf_mark(r,&fields,1))c->x=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"z")){if(lvf_mark(r,&fields,2))c->z=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"data")){if(lvf_mark(r,&fields,4)&&!lvf_decode(lvf_str(r),c->data))r->err=1;}
  else lvf_skip(r,0);
 }while(!r->err&&lvf_take(r,','));
 if(fields!=7)r->err=1;
 lvf_need(r,'}');
}
static inline void *lvf_grow(LVFReader *r,void *old,size_t previous,size_t next){
 const size_t limit=128u*1024u*1024u;
 if(previous>next||next-previous>limit-r->allocated){r->err=1;return NULL;}
 void *a=realloc(old,next);
 if(!a){r->err=1;return NULL;}
 r->allocated+=next-previous;return a;
}
static inline void lvf_records(LVFReader *r,LVFWorld *w,int frozen){
 if(lvf_literal(r,"null"))return;
 if(!lvf_need(r,'[')||lvf_take(r,']'))return;
 size_t count=0,cap=0,limit=frozen?LVF_MAX_FROZEN:LVF_MAX_EDITS;
 do{
  if(count==limit){r->err=1;return;}
  if(count==cap){
   size_t previous=cap;
   cap=cap?cap*2:frozen?4:32;
   if(cap>limit)cap=limit;
   if(frozen){
    void *a=lvf_grow(r,w->frozen,previous*sizeof(*w->frozen),cap*sizeof(*w->frozen));if(!a){r->err=1;return;}w->frozen=a;
   }else{
    void *a=lvf_grow(r,w->edits,previous*sizeof(*w->edits),cap*sizeof(*w->edits));if(!a){r->err=1;return;}w->edits=a;
   }
  }
  if(frozen)lvf_frozen(r,&w->frozen[count]);
  else lvf_edit(r,&w->edits[count]);
  count++;
 }while(!r->err&&lvf_take(r,','));
 if(!lvf_need(r,']'))return;
 if(frozen)w->frozen_count=count;else w->edit_count=count;
}
static inline void lvf_cell(LVFReader *r,LVFMarker *m){
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"X")){if(lvf_mark(r,&fields,1))m->x=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"Z")){if(lvf_mark(r,&fields,2))m->z=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else lvf_skip(r,0);
 }while(!r->err&&lvf_take(r,','));
 if(fields!=3)r->err=1;
 lvf_need(r,'}');
}
static inline void lvf_marker(LVFReader *r,LVFMarker *m,int kind){
 if(kind!=LVF_EXPEDITION&&kind!=LVF_RAMP){lvf_cell(r,m);return;}
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;const char *key=kind==LVF_EXPEDITION?"generation":"side";
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"cell")){if(lvf_mark(r,&fields,1))lvf_cell(r,m);}
  else if(lvf_name(s,key)){if(lvf_mark(r,&fields,2))m->value=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else lvf_skip(r,0);
 }while(!r->err&&lvf_take(r,','));
 if(fields!=3)r->err=1;
 lvf_need(r,'}');
}
static inline void lvf_legacy_village(LVFReader *r,LVFVillage *v){
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"X")){if(lvf_mark(r,&fields,1))v->x=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"Y")){if(lvf_mark(r,&fields,2))v->y=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"Z")){if(lvf_mark(r,&fields,4))v->z=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"Biome")){
   if(lvf_mark(r,&fields,8)){
    LVFStr b=lvf_str(r);
    if(r->err||b.escape||b.n>=sizeof(v->biome)){r->err=1;return;}
    memcpy(v->biome,b.p,b.n);v->biome[b.n]=0;
   }
  }
  else if(lvf_name(s,"Legacy")){if(lvf_mark(r,&fields,16))v->legacy=lvf_bool(r);}
  else if(lvf_name(s,"Layout")){if(lvf_mark(r,&fields,32))v->layout=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else lvf_skip(r,0);
 }while(!r->err&&lvf_take(r,','));
 if(fields!=63)r->err=1;
 lvf_need(r,'}');
}
static inline void lvf_migration_records(LVFReader *r,LVFWorld *w,int kind){
 if(lvf_literal(r,"null")||!lvf_need(r,'[')||lvf_take(r,']'))return;
 enum { limit=8192 };
 size_t cap=0,count=0;
 do {
  if(count==limit){r->err=1;return;}
  if(count==cap){
   size_t previous=cap;cap=cap?cap*2:8;
   if(kind<0){
    void *p=lvf_grow(r,w->villages,previous*sizeof(*w->villages),cap*sizeof(*w->villages));
    if(!p)return;
    w->villages=p;
   }else{
    LVFMarkerList *a=&w->marks[kind];
    void *p=lvf_grow(r,a->data,previous*sizeof(*a->data),cap*sizeof(*a->data));
    if(!p)return;
    a->data=p;
   }
  }
  if(kind<0){
   w->villages[count]=(LVFVillage){0};lvf_legacy_village(r,&w->villages[count]);
  }else{
   w->marks[kind].data[count]=(LVFMarker){0};lvf_marker(r,&w->marks[kind].data[count],kind);
  }
  count++;
 }while(!r->err&&lvf_take(r,','));
 if(lvf_need(r,']')){
  if(kind<0)w->village_count=count;else w->marks[kind].count=count;
 }
}
static inline void lvf_world(LVFReader *r,LVFWorld *w){
 if(!lvf_need(r,'{'))return;
 unsigned fields=0;
 do{
  LVFStr s=lvf_str(r);
  if(s.escape||!lvf_need(r,':')){r->err=1;return;}
  if(lvf_name(s,"seed")){if(lvf_mark(r,&fields,1))w->seed=(uint32_t)lvf_int(r,0,UINT32_MAX);}
  else if(lvf_name(s,"gen")){if(lvf_mark(r,&fields,2))w->gen=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"spruceSpecies")){if(lvf_mark(r,&fields,4))w->spruce=lvf_bool(r);}
  else if(lvf_name(s,"caveLayout")){if(lvf_mark(r,&fields,8))w->cave_layout=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"depthsLayout")){if(lvf_mark(r,&fields,16))w->depths_layout=(int)lvf_int(r,INT_MIN,INT_MAX);}
  else if(lvf_name(s,"edits")){if(lvf_mark(r,&fields,32))lvf_records(r,w,0);}
  else if(lvf_name(s,"frozen")){if(lvf_mark(r,&fields,64))lvf_records(r,w,1);}
  else if(lvf_name(s,"surveyRedesign")){if(lvf_mark(r,&fields,128))w->survey_redesign=lvf_bool(r);}
  else if(lvf_name(s,"rampPatch")){if(lvf_mark(r,&fields,256))w->ramp_patch=lvf_bool(r);}
  else if(lvf_name(s,"legacyVillages")){if(lvf_mark(r,&fields,512))lvf_migration_records(r,w,-1);}
  else{
   static const char *const keys[LVF_MARK_TYPE_COUNT]={
    "surveyVeto","legacyStations","expeditionVillages","legacyRamps","harborVeto",
    "v7VillageCells","v8VillageCells","v9VillageCells","v10VillageCells","v11VillageCells"
   };
   int kind=0;
   while(kind<LVF_MARK_TYPE_COUNT&&!lvf_name(s,keys[kind]))kind++;
   if(kind==LVF_MARK_TYPE_COUNT){w->other_terrain_fields=1;lvf_skip(r,0);}
   else if(lvf_mark(r,&fields,1024u<<kind))lvf_migration_records(r,w,kind);
  }
 }while(!r->err&&lvf_take(r,','));
 if((fields&3)!=3)r->err=1;
 lvf_need(r,'}');
}
/* A successful result owns allocations and needs lvf_dispose. On failure the
 * result is untouched. Supply a fresh/zero destination; no in-place replacing. */
static inline int lvf_parse(const char *json,size_t n,int form,LVFWorld *out){
 if(!json||!out||!n||n>128u*1024u*1024u||(form!=LVF_RAW_WORLD&&form!=LVF_GAME_WORLD))return 0;
 LVFReader r={json,json+n,0,0};
 LVFWorld w={0};
 if(form==LVF_RAW_WORLD)lvf_world(&r,&w);
 else if(lvf_need(&r,'{')){
  unsigned found=0;
  do{
   LVFStr s=lvf_str(&r);
   if(s.escape||!lvf_need(&r,':')){r.err=1;break;}
   if(lvf_name(s,"world")){if(lvf_mark(&r,&found,1))lvf_world(&r,&w);}
   else lvf_skip(&r,0);
  }while(!r.err&&lvf_take(&r,','));
  if(!found)r.err=1;
  lvf_need(&r,'}');
 }
 lvf_ws(&r);
 if(r.err||r.p!=r.end){lvf_dispose(&w);return 0;}
 *out=w;return 1;
}
/* Boot-time cave branch flags from loadCaveLayout, before any upgrade. */
static inline int lvf_legacy_caves(const LVFWorld *w){return w->cave_layout!=2&&w->cave_layout!=3;}
static inline int lvf_woven_caves(const LVFWorld *w){return w->cave_layout==3&&w->gen>=14;}
/* World-only evidence of the Go pre-Expanse realm. In a full DiskGame, a
 * false result with no explicit layout still needs player/storage evidence. */
static inline int lvf_depths_world_only(const LVFWorld *w){
 if(w->depths_layout==1||w->depths_layout==2)return w->depths_layout;
 for(size_t i=0;i<w->edit_count;i++){
  LVFEdit e=w->edits[i];
  if(e.x>=4096&&e.x<4224&&e.z>=-64&&e.z<64)return 1;
 }
 for(size_t i=0;i<w->frozen_count;i++){
  const LVFFrozen *c=&w->frozen[i];
  if(c->x>=256&&c->x<264&&c->z>=-4&&c->z<4)return 1;
 }
 return 2;
}
#endif
