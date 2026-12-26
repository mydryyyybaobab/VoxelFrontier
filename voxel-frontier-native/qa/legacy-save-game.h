/* Read-only DiskGame projection for future native offline import. Player-map
 * keys are live-session credentials in Go; this parser never retains them. */
#ifndef VF_LEGACY_SAVE_GAME_H
#define VF_LEGACY_SAVE_GAME_H
#include "legacy-save-browser.h"
#include <locale.h>
#include <math.h>
#include <stddef.h>

enum { LG_SLOTS=36,LG_MAX_PLAYERS=2048,LG_MAX_RECORDS=32768,LG_MAX_MARKS=4096 };
typedef struct {double x,y,z;} LGVec;
typedef struct {int x,y,z;} LGPos;
typedef struct {char id[64];int n,dur;} LGStack;
typedef LGStack LGBag[LG_SLOTS];
typedef struct {int x,y,z;char kind[32];} LGMark;
typedef struct {void *data;size_t len;} LGList;
typedef struct {int version,sheltered,wood,bench,pick,fire,iron,deaths;} LGSurvival;
typedef struct {
 int visited,has_return,warden_ready,warden_defeated,reward_claimed,fortress_discovered,has_checkpoint;
 LGVec gate_return;double return_yaw;LGPos fortress_checkpoint;
} LGDepths;
typedef struct {uint64_t rev;char id[64];int count,claimed_day,marks,first_supply;LGPos origin;LGList cells;} LGOrders;
typedef struct {int role,x,z,claimed_day,completed;} LGQuest;
typedef struct {
 char name[97]; LGVec pos; double hp,food,bandage_wait,oxygen;
 int critical,pvp,crouching,has_depths,has_survey,has_orders,has_quest;
 LGSurvival survival;LGDepths depths;LGBag bag;LGMark survey;LGList survey_log;LGOrders orders;LGQuest quest;
} LGPlayer;
typedef struct {int x,y,z;LGBag bag;} LGChest;
typedef struct {int x,y,z;LGStack input,fuel,output;double burn,progress;} LGKiln;
typedef struct {int x,y,z;double remaining;} LGCrop;
typedef struct {char id[64],item[64];int n,dur;LGVec pos;double vy,age;} LGDrop;
typedef struct {
 LVFWorld world;double time;LGList players,chests,kilns,crops,drops;
} LGGame;
enum { LG_INT,LG_FLOAT,LG_BOOL,LG_STRING,LG_OBJECT,LG_FIXED,LG_LIST,LG_PLAYERS,LG_WORLD,LG_U64 };
typedef struct LGType LGType;
typedef struct {const char *key;size_t offset;const LGType *type;size_t present;} LGField;
struct LGType {int kind;size_t size,limit;const LGField *fields;const LGType *elem;unsigned flags;};
enum { LG_NULLABLE=1,LG_NULL_ELEMENTS=2 };

static inline void lg_players_dispose(LGList *list){
 LGPlayer *players=list->data;
 for(size_t i=0;i<list->len;i++){free(players[i].survey_log.data);free(players[i].orders.cells.data);}
 free(players);*list=(LGList){0};
}
static inline void lg_dispose(LGGame *g){
 lvf_dispose(&g->world);lg_players_dispose(&g->players);
 free(g->chests.data);free(g->kilns.data);free(g->crops.data);free(g->drops.data);
 *g=(LGGame){0};
}
static inline unsigned lg_hex(unsigned x){return x<='9'?x-'0':(x|32u)-'a'+10;}
static inline unsigned lg_u16(const char *s){
 return (lg_hex((unsigned char)s[0])<<12)|(lg_hex((unsigned char)s[1])<<8)|
        (lg_hex((unsigned char)s[2])<<4)|lg_hex((unsigned char)s[3]);
}
static inline int lg_put_utf8(char *out,size_t cap,size_t *m,unsigned cp){
 unsigned n=cp<128?1:cp<2048?2:cp<65536?3:4;
 if(!cp||*m+n>=cap)return 0;
 static const unsigned prefix[]={0,0,0xc0,0xe0,0xf0};
 if(n==1){out[(*m)++]=(char)cp;return 1;}
 out[(*m)++]=(char)(prefix[n]|(cp>>(6*(n-1))));
 while(--n)out[(*m)++]=(char)(0x80|((cp>>(6*(n-1)))&63));
 return 1;
}
static inline int lg_decode_string(LVFStr s,char *out,size_t cap){
 size_t m=0;
 for(size_t i=0;i<s.n;i++){
  unsigned c=(unsigned char)s.p[i];
  if(c!='\\'){if(m+1>=cap)return 0;out[m++]=(char)c;continue;}
  c=(unsigned char)s.p[++i];
  if(c=='u'){
   unsigned cp=lg_u16(s.p+i+1);i+=4;
   if(cp>=0xd800&&cp<=0xdbff){
    if(i+6>=s.n||s.p[i+1]!='\\'||s.p[i+2]!='u')return 0;
    unsigned low=lg_u16(s.p+i+3);if(low<0xdc00||low>0xdfff)return 0;
    cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);i+=6;
   }else if(cp>=0xdc00&&cp<=0xdfff)return 0;
   if(!lg_put_utf8(out,cap,&m,cp))return 0;
  }else{
   if(c=='b')c=8;else if(c=='f')c=12;else if(c=='n')c=10;else if(c=='r')c=13;else if(c=='t')c=9;
   if(m+1>=cap)return 0;
   out[m++]=(char)c;
  }
 }
 out[m]=0;return 1;
}
static inline double lg_float(LVFReader *r){
 LVFStr s=lvf_number(r);char text[96],*end=NULL;
 if(r->err||!s.n||s.n>=sizeof(text)){r->err=1;return 0;}
 memcpy(text,s.p,s.n);text[s.n]=0;
 double f=strtod(text,&end);
 if(!end||*end||!isfinite(f))r->err=1;
 return f;
}
static inline uint64_t lg_u64(LVFReader *r){
 LVFStr s=lvf_number(r);
 if(r->err||!s.n||s.n>20||s.escape||s.p[0]=='-'){r->err=1;return 0;}
 uint64_t v=0;
 for(size_t i=0;i<s.n;i++){
  unsigned d=(unsigned)(s.p[i]-'0');
  if(v>UINT64_MAX/10||(v==UINT64_MAX/10&&d>UINT64_MAX%10)){r->err=1;return 0;}
  v=v*10+d;
 }
 return v;
}

static const LGType lg_integer={LG_INT,sizeof(int),0,NULL,NULL,0};
static const LGType lg_real={LG_FLOAT,sizeof(double),0,NULL,NULL,0};
static const LGType lg_switch={LG_BOOL,sizeof(int),0,NULL,NULL,0};
static const LGType lg_rev={LG_U64,sizeof(uint64_t),0,NULL,NULL,0};
static const LGType lg_artifact_id={LG_STRING,64,0,NULL,NULL,0};
static const LGType lg_display={LG_STRING,97,0,NULL,NULL,0};
static const LGType lg_kind={LG_STRING,32,0,NULL,NULL,0};
static const LGType lg_world_type={LG_WORLD,sizeof(LVFWorld),0,NULL,NULL,0};
#define LG_F(S,m,k,T) {k,offsetof(S,m),&T,0}
#define LG_P(S,m,k,T,has) {k,offsetof(S,m),&T,offsetof(S,has)+1}
#define LG_FIELDS(a) (sizeof(a)/sizeof(*(a))),a
static const LGField lg_pos_f[]={LG_F(LGPos,x,"x",lg_integer),LG_F(LGPos,y,"y",lg_integer),LG_F(LGPos,z,"z",lg_integer)};
static const LGType lg_pos_t={LG_OBJECT,sizeof(LGPos),LG_FIELDS(lg_pos_f),NULL,0};
static const LGType lg_pos_ptr={LG_OBJECT,sizeof(LGPos),LG_FIELDS(lg_pos_f),NULL,LG_NULLABLE};
static const LGField lg_vec_f[]={LG_F(LGVec,x,"x",lg_real),LG_F(LGVec,y,"y",lg_real),LG_F(LGVec,z,"z",lg_real)};
static const LGType lg_vec_t={LG_OBJECT,sizeof(LGVec),LG_FIELDS(lg_vec_f),NULL,0};
static const LGType lg_vec_ptr={LG_OBJECT,sizeof(LGVec),LG_FIELDS(lg_vec_f),NULL,LG_NULLABLE};
static const LGField lg_stack_f[]={LG_F(LGStack,id,"id",lg_artifact_id),LG_F(LGStack,n,"n",lg_integer),LG_F(LGStack,dur,"dur",lg_integer)};
static const LGType lg_stack_t={LG_OBJECT,sizeof(LGStack),LG_FIELDS(lg_stack_f),NULL,0};
static const LGType lg_bag_t={LG_FIXED,sizeof(LGBag),LG_SLOTS,NULL,&lg_stack_t,0};
static const LGField lg_mark_f[]={
 LG_F(LGMark,x,"x",lg_integer),LG_F(LGMark,y,"y",lg_integer),LG_F(LGMark,z,"z",lg_integer),LG_F(LGMark,kind,"kind",lg_kind)
};
static const LGType lg_mark_t={LG_OBJECT,sizeof(LGMark),LG_FIELDS(lg_mark_f),NULL,0};
static const LGType lg_mark_ptr={LG_OBJECT,sizeof(LGMark),LG_FIELDS(lg_mark_f),NULL,LG_NULLABLE};
static const LGType lg_journal_t={LG_LIST,sizeof(LGList),LG_MAX_MARKS,NULL,&lg_mark_t,LG_NULLABLE};
static const LGField lg_survival_f[]={
 LG_F(LGSurvival,version,"version",lg_integer),LG_F(LGSurvival,sheltered,"sheltered",lg_switch),
 LG_F(LGSurvival,wood,"wood",lg_switch),LG_F(LGSurvival,bench,"bench",lg_switch),
 LG_F(LGSurvival,pick,"pick",lg_switch),LG_F(LGSurvival,fire,"fire",lg_switch),LG_F(LGSurvival,iron,"iron",lg_switch),
 LG_F(LGSurvival,deaths,"deaths",lg_integer)
};
static const LGType lg_survival_t={LG_OBJECT,sizeof(LGSurvival),LG_FIELDS(lg_survival_f),NULL,0};
static const LGField lg_depths_f[]={
 LG_F(LGDepths,visited,"visited",lg_switch),LG_P(LGDepths,gate_return,"return",lg_vec_ptr,has_return),
 LG_F(LGDepths,return_yaw,"returnYaw",lg_real),LG_F(LGDepths,warden_ready,"wardenReady",lg_switch),
 LG_F(LGDepths,warden_defeated,"wardenDefeated",lg_switch),LG_F(LGDepths,reward_claimed,"rewardClaimed",lg_switch),
 LG_F(LGDepths,fortress_discovered,"fortressDiscovered",lg_switch),
 LG_P(LGDepths,fortress_checkpoint,"fortressCheckpoint",lg_pos_ptr,has_checkpoint)
};
static const LGType lg_depths_t={LG_OBJECT,sizeof(LGDepths),LG_FIELDS(lg_depths_f),NULL,LG_NULLABLE};
static const LGType lg_cells_t={LG_LIST,sizeof(LGList),LG_MAX_MARKS,NULL,&lg_pos_t,LG_NULLABLE};
static const LGField lg_orders_f[]={
 LG_F(LGOrders,rev,"rev",lg_rev),LG_F(LGOrders,id,"id",lg_artifact_id),LG_F(LGOrders,count,"count",lg_integer),
 LG_F(LGOrders,origin,"origin",lg_pos_t),LG_F(LGOrders,cells,"cells",lg_cells_t),
 LG_F(LGOrders,claimed_day,"claimedDay",lg_integer),LG_F(LGOrders,marks,"marks",lg_integer),LG_F(LGOrders,first_supply,"firstSupply",lg_integer)
};
static const LGType lg_orders_t={LG_OBJECT,sizeof(LGOrders),LG_FIELDS(lg_orders_f),NULL,LG_NULLABLE};
static const LGField lg_quest_f[]={
 LG_F(LGQuest,role,"role",lg_integer),LG_F(LGQuest,x,"x",lg_integer),LG_F(LGQuest,z,"z",lg_integer),
 LG_F(LGQuest,claimed_day,"claimedDay",lg_integer),LG_F(LGQuest,completed,"completed",lg_integer)
};
static const LGType lg_quest_t={LG_OBJECT,sizeof(LGQuest),LG_FIELDS(lg_quest_f),NULL,LG_NULLABLE};
static const LGField lg_player_f[]={
 LG_F(LGPlayer,name,"name",lg_display),LG_F(LGPlayer,pos,"pos",lg_vec_t),LG_F(LGPlayer,hp,"hp",lg_real),
 LG_F(LGPlayer,food,"food",lg_real),LG_F(LGPlayer,bandage_wait,"bandageWait",lg_real),LG_F(LGPlayer,oxygen,"oxygen",lg_real),
 LG_F(LGPlayer,critical,"critical",lg_switch),LG_F(LGPlayer,pvp,"pvp",lg_switch),LG_F(LGPlayer,crouching,"crouching",lg_switch),
 LG_F(LGPlayer,survival,"survival",lg_survival_t),LG_P(LGPlayer,depths,"depths",lg_depths_t,has_depths),
 LG_F(LGPlayer,bag,"bag",lg_bag_t),LG_P(LGPlayer,survey,"survey",lg_mark_ptr,has_survey),
 LG_F(LGPlayer,survey_log,"surveyLog",lg_journal_t),LG_P(LGPlayer,orders,"fieldOrders",lg_orders_t,has_orders),LG_P(LGPlayer,quest,"villageQuest",lg_quest_t,has_quest)
};
static const LGType lg_player_t={LG_OBJECT,sizeof(LGPlayer),LG_FIELDS(lg_player_f),NULL,0};
static const LGType lg_players_t={LG_PLAYERS,sizeof(LGList),LG_MAX_PLAYERS,NULL,&lg_player_t,LG_NULLABLE|LG_NULL_ELEMENTS};
static const LGField lg_chest_f[]={
 LG_F(LGChest,x,"x",lg_integer),LG_F(LGChest,y,"y",lg_integer),LG_F(LGChest,z,"z",lg_integer),LG_F(LGChest,bag,"Bag",lg_bag_t)
};
static const LGType lg_chest_t={LG_OBJECT,sizeof(LGChest),LG_FIELDS(lg_chest_f),NULL,0};
static const LGType lg_chests_t={LG_LIST,sizeof(LGList),LG_MAX_RECORDS,NULL,&lg_chest_t,LG_NULLABLE};
static const LGField lg_kiln_f[]={
 LG_F(LGKiln,x,"x",lg_integer),LG_F(LGKiln,y,"y",lg_integer),LG_F(LGKiln,z,"z",lg_integer),
 LG_F(LGKiln,input,"input",lg_stack_t),LG_F(LGKiln,fuel,"fuel",lg_stack_t),LG_F(LGKiln,output,"output",lg_stack_t),
 LG_F(LGKiln,burn,"burn",lg_real),LG_F(LGKiln,progress,"progress",lg_real)
};
static const LGType lg_kiln_t={LG_OBJECT,sizeof(LGKiln),LG_FIELDS(lg_kiln_f),NULL,0};
static const LGType lg_kilns_t={LG_LIST,sizeof(LGList),LG_MAX_RECORDS,NULL,&lg_kiln_t,LG_NULLABLE};
static const LGField lg_crop_f[]={
 LG_F(LGCrop,x,"x",lg_integer),LG_F(LGCrop,y,"y",lg_integer),LG_F(LGCrop,z,"z",lg_integer),LG_F(LGCrop,remaining,"remaining",lg_real)
};
static const LGType lg_crop_t={LG_OBJECT,sizeof(LGCrop),LG_FIELDS(lg_crop_f),NULL,0};
static const LGType lg_crops_t={LG_LIST,sizeof(LGList),LG_MAX_RECORDS,NULL,&lg_crop_t,LG_NULLABLE};
static const LGField lg_drop_f[]={
 LG_F(LGDrop,id,"id",lg_artifact_id),LG_F(LGDrop,item,"item",lg_artifact_id),LG_F(LGDrop,n,"n",lg_integer),
 LG_F(LGDrop,dur,"dur",lg_integer),LG_F(LGDrop,pos,"pos",lg_vec_t),LG_F(LGDrop,vy,"vy",lg_real),LG_F(LGDrop,age,"age",lg_real)
};
static const LGType lg_drop_t={LG_OBJECT,sizeof(LGDrop),LG_FIELDS(lg_drop_f),NULL,0};
static const LGType lg_drops_t={LG_LIST,sizeof(LGList),LG_MAX_RECORDS,NULL,&lg_drop_t,LG_NULLABLE|LG_NULL_ELEMENTS};
static const LGField lg_game_f[]={
 LG_F(LGGame,world,"world",lg_world_type),LG_F(LGGame,time,"time",lg_real),LG_F(LGGame,players,"players",lg_players_t),
 LG_F(LGGame,chests,"chests",lg_chests_t),LG_F(LGGame,kilns,"kilns",lg_kilns_t),
 LG_F(LGGame,crops,"crops",lg_crops_t),LG_F(LGGame,drops,"drops",lg_drops_t)
};
static const LGType lg_game_t={LG_OBJECT,sizeof(LGGame),LG_FIELDS(lg_game_f),NULL,0};
#undef LG_FIELDS
#undef LG_F
#undef LG_P

static inline void lg_value(LVFReader *r,const LGType *t,void *out);
static inline void lg_object(LVFReader *r,const LGType *t,void *out){
 if(!lvf_need(r,'{'))return;
 unsigned seen=0;unsigned char *base=out;
 if(!lvf_take(r,'}')){
  do{
   LVFStr key=lvf_str(r);
   if(key.escape||!lvf_need(r,':')){r->err=1;break;}
   size_t i=0;while(i<t->limit&&!lvf_name(key,t->fields[i].key))i++;
   if(i>=t->limit){lvf_skip(r,0);continue;}
   const LGField *f=&t->fields[i];
   if(!lvf_mark(r,&seen,1u<<i))break;
   if((f->type->flags&LG_NULLABLE)&&lvf_literal(r,"null"))continue;
   lg_value(r,f->type,base+f->offset);
   if(f->present&&!r->err)*(int *)(base+f->present-1)=1;
  }while(!r->err&&lvf_take(r,','));
  lvf_need(r,'}');
 }
 if(t==&lg_game_t&&!(seen&1))r->err=1; /* must not accept unrelated JSON */
}
static inline void lg_list(LVFReader *r,const LGType *t,LGList *out){
 int players=t->kind==LG_PLAYERS;
 if(!lvf_need(r,players?'{':'[')||lvf_take(r,players?'}':']'))return;
 size_t cap=0,entries=0;
 do{
  if(++entries>t->limit){r->err=1;return;}
  if(players){(void)lvf_str(r);if(!lvf_need(r,':'))return;}
  if((t->flags&LG_NULL_ELEMENTS)&&lvf_literal(r,"null"))continue;
  if(out->len==cap){
   size_t previous=cap;
   cap=cap?cap*2:4;
   if(cap>t->limit)cap=t->limit;
   if(t->elem->size>SIZE_MAX/cap){r->err=1;return;}
   void *p=lvf_grow(r,out->data,previous*t->elem->size,cap*t->elem->size);if(!p){r->err=1;return;}out->data=p;
  }
  void *p=(unsigned char *)out->data+out->len++*t->elem->size;
  memset(p,0,t->elem->size);lg_value(r,t->elem,p);
 }while(!r->err&&lvf_take(r,','));
 lvf_need(r,players?'}':']');
}
static inline void lg_value(LVFReader *r,const LGType *t,void *out){
 if(r->err)return;
 switch(t->kind){
  case LG_INT:*(int *)out=(int)lvf_int(r,INT_MIN,INT_MAX);break;
  case LG_FLOAT:*(double *)out=lg_float(r);break;
  case LG_BOOL:*(int *)out=lvf_bool(r);break;
  case LG_U64:*(uint64_t *)out=lg_u64(r);break;
  case LG_STRING:{LVFStr s=lvf_str(r);if(!r->err&&!lg_decode_string(s,out,t->size))r->err=1;break;}
  case LG_OBJECT:lg_object(r,t,out);break;
  case LG_LIST:case LG_PLAYERS:lg_list(r,t,out);break;
  case LG_WORLD:lvf_world(r,out);break;
  case LG_FIXED:
   if(!lvf_need(r,'['))break;
   for(size_t i=0;i<t->limit&&!r->err;i++){
    if(i&&!lvf_need(r,','))break;
    lg_value(r,t->elem,(char *)out+i*t->elem->size);
   }
   lvf_need(r,']');break;
 }
}
/* Fresh/zero out on entry; no modification to out on failure. Float parsing
 * requires the C decimal point (as used by the standalone native client). */
static inline int lg_parse(const char *json,size_t n,LGGame *out){
 if(!json||!out||!n||n>128u*1024u*1024u||strcmp(localeconv()->decimal_point,"."))return 0;
 LVFReader r={json,json+n,0,0};LGGame game={0};
 lg_value(&r,&lg_game_t,&game);lvf_ws(&r);
 if(r.err||r.p!=r.end){lg_dispose(&game);return 0;}
 *out=game;return 1;
}
static inline int lg_old_depths(double x,double z){return x>=4096&&x<4224&&z>=-64&&z<64;}
static inline int lg_has_depths_activity(const LGGame *g){
 const LGPlayer *p=g->players.data;
 for(size_t i=0;i<g->players.len;i++){
  const LGDepths *d=&p[i].depths;
  if(lg_old_depths(p[i].pos.x,p[i].pos.z)||d->visited||d->has_return||d->warden_ready||
    d->warden_defeated||d->reward_claimed||d->fortress_discovered||d->has_checkpoint)return 1;
 }
 const LGChest *ch=g->chests.data;
 for(size_t i=0;i<g->chests.len;i++)if(lg_old_depths(ch[i].x,ch[i].z))return 1;
 const LGKiln *ki=g->kilns.data;
 for(size_t i=0;i<g->kilns.len;i++)if(lg_old_depths(ki[i].x,ki[i].z))return 1;
 const LGCrop *cr=g->crops.data;
 for(size_t i=0;i<g->crops.len;i++)if(lg_old_depths(cr[i].x,cr[i].z))return 1;
 const LGDrop *d=g->drops.data;
 for(size_t i=0;i<g->drops.len;i++)if(lg_old_depths(d[i].pos.x,d[i].pos.z))return 1;
 return 0;
}
static inline int lg_depths_layout(const LGGame *g){
 int raw=lvf_depths_world_only(&g->world);
 if(g->world.depths_layout==1||g->world.depths_layout==2)return raw;
 return raw==1||lg_has_depths_activity(g)?1:2;
}
#endif
