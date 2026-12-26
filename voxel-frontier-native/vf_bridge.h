#ifndef VF_BRIDGE_H
#define VF_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
#define VF_SLOTS 36
#define VF_ACTORS 64
#define VF_CHUNK 16384
#define VF_TEXT 256
#define VF_RECIPES 128
#define VF_STORAGE 54
#define VF_OFFERS 12
#define VF_CHAT 6
#define VF_CHAT_TEXT 1025
#define VF_CHAT_HISTORY 100
#define VF_JOURNAL_MARKS 32
#define VF_ROSTER 256
#define VF_SCENE_PROPS 64
#define VF_SCENE_EVENTS 64
enum { VF_CLEAR, VF_RAIN, VF_SNOW };
enum { VS_NONE, VS_BENCH, VS_CHEST, VS_KILN, VS_TRADE };
enum { VA_USE, VA_CRAFT, VA_DROP, VA_SWAP, VA_CLOSE, VA_CHEST_PUT, VA_CHEST_TAKE, VA_CHEST_MOVE, VA_KILN_PUT, VA_KILN_TAKE, VA_CHEST_ONE, VA_CHEST_HALF, VA_TAKE_ONE, VA_TAKE_HALF, VA_TRADE, VA_ROUTE_RETURN, VA_FIELD_ACCEPT, VA_FIELD_CANCEL, VA_FIELD_CLAIM, VA_SWAP_ONE, VA_SWAP_HALF, VA_CHEST_MOVE_ONE, VA_CHEST_MOVE_HALF, VA_PVP, VA_QUEST_ACCEPT, VA_QUEST_CANCEL, VA_QUEST_DELIVER };
typedef struct { float forward, strafe, yaw, pitch; int jump, sprint, crouch, attack, slot, active, auto_jump; } VFInput;
typedef struct { char id[48]; int count, durability; } VFStack;
typedef struct { char id[48]; int count, workbench, ingredients; VFStack cost[8]; } VFRecipe;
enum { VF_CUE_NONE,VF_CUE_EMBER,VF_CUE_ARROW,VF_CUE_SLASH,VF_CUE_SLAM };
typedef struct {
 float x,y,z; int type; float yaw; int moving;
 float pitch, target_x,target_y,target_z;
 int cue, has_target;
} VFActor;
typedef struct { char id[48]; VFStack in,out; } VFOffer;
typedef struct { char who[48],text[VF_CHAT_TEXT]; } VFChat;
/* Decode one complete UTF-8 scalar, refusing overlong, surrogate and out-of-range
   encodings. A chat message permits at most 256 printable Unicode scalars. */
static inline size_t vf_utf8_step(const unsigned char *p,size_t n,uint32_t *value){
 if(!n)return 0;
 unsigned a=p[0];size_t len;uint32_t v;
 if(a<0x80){len=1;v=a;}
 else if(a>=0xc2&&a<=0xdf){len=2;v=a&31;}
 else if(a>=0xe0&&a<=0xef){len=3;v=a&15;}
 else if(a>=0xf0&&a<=0xf4){len=4;v=a&7;}
 else return 0;
 if(len>n)return 0;
 for(size_t j=1;j<len;j++){if((p[j]&0xc0)!=0x80)return 0;v=(v<<6)|(p[j]&63);}
 if((len==2&&v<0x80)||(len==3&&v<0x800)||(len==4&&v<0x10000)||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return 0;
 if(value)*value=v;
 return len;
}
static inline int vf_chat_char_count(const char *s,size_t len){
 int count=0;const unsigned char *p=(const unsigned char *)s;
 for(size_t i=0;i<len;){uint32_t v;size_t w=vf_utf8_step(p+i,len-i,&v);
  if(!w||v<32||(v>=127&&v<=159))return -1;
  i+=w;if(++count>256)return -1;
 }
 return count;
}

typedef struct { char name[96]; int depths; } VFRoster;
typedef struct {int x,y,z;} VFScenePos;
typedef struct {VFScenePos pos;int block;uint64_t seq;} VFSceneEvent;
enum { VF_F_NONE,VF_F_TIMBER,VF_F_STONE,VF_F_SCOUT,VF_F_TORCHES,VF_F_ANGLING,VF_F_GARDEN };
enum { VF_FS_NONE,VF_FS_TORCH,VF_FS_BREAD,VF_FS_BANDAGE };
typedef struct { int id,goal,count,supply,supply_count; } VFFieldCard;
typedef struct {
 uint64_t rev;
 int available,day,marks,claimed;
 VFFieldCard board[3],active;
} VFField;
static inline const char *vf_field_id(int i){
 static const char *const names[]={"","timber","stone","scout","torches","angling","garden"};
 return i>0&&i<VF_F_GARDEN+1?names[i]:"";
}
typedef struct {
 int kind,x,y,z;
} VFJournalMark;
static inline const char *vf_journal_kind(int kind){
 static const char *const name[]={"","village","station","camp"};
 return kind>=1&&kind<=3?name[kind]:"";
}
/* Village supply contracts are independent of the existing field board. */
typedef struct {int role,x,z,claimed_day,completed;} VFQuestSave;
typedef struct {int available,day,completed,claimed,offer,active,x,z,progress,return_here;} VFQuest;
typedef struct {const char *cost;int goal,reward;} VFQuestDef;
static inline VFQuestDef vf_quest_def(int role){
 switch(role){
 case 8:return (VFQuestDef){"wheat",6,3};
 case 9:return (VFQuestDef){"copper_ingot",4,2};
 case 10:return (VFQuestDef){"raw_fish",3,2};
 case 11:return (VFQuestDef){"planks",16,2};
 case 12:return (VFQuestDef){"cobble",24,2};
 default:return (VFQuestDef){0};
 }
}
static inline int vf_quest_saved_valid(VFQuestSave s,int day){
 return s.completed>=0&&s.completed<=99999&&s.claimed_day>=0&&s.claimed_day<=day&&
 (!s.completed==!s.claimed_day)&&
 ((!s.role&&!s.x&&!s.z)||(vf_quest_def(s.role).goal&&s.x>=-2048&&s.x<2048&&s.z>=-2048&&s.z<2048));
}
typedef struct {
 double x,y,z,eye,hp,food,time,progress;
 double forced_yaw,forced_pitch;
 uint64_t view_seq;
 uint64_t hit_seq,strike_seq;
 double hit_damage,strike_damage;
 int critical;
 uint64_t revision;
 uint32_t seed;
 int weather,afk,landmark;
 unsigned survival_flags;
 unsigned depth_progress;
 int deaths,sheltered;
 double oxygen;
 int target, tx,ty,tz, actor_count, workbench;
 char target_name[48];
 double bandage_wait;int fish_open;
 int station, storage_count, fishing, bite;
 int route_kind,route_x,route_y,route_z,route_history;
 VFJournalMark journal[VF_JOURNAL_MARKS];
 char route_return_id[48];
 int actor_target, profession, offer_count;
 int market,market_x,market_z,biome,world_gen,discover,survey,survey_x,survey_z,dimension,depth_wins,depth_prize;
 double actor_hp;
 VFOffer offers[VF_OFFERS];
 int chat_count;
 uint64_t chat_seq;
 int pvp,player_count,roster_count;
 VFRoster roster[VF_ROSTER];
 VFChat chat[VF_CHAT];
 int open_chest_count,heat_count,scene_event_count;
 VFScenePos open_chests[VF_SCENE_PROPS],heat_sources[VF_SCENE_PROPS];
 uint64_t scene_epoch,scene_seq;VFSceneEvent scene_events[VF_SCENE_EVENTS];
 double kiln_burn,kiln_progress, bob_x,bob_y,bob_z;
 VFStack storage[VF_STORAGE];
 VFStack bag[VF_SLOTS];
 VFActor actors[VF_ACTORS];
 VFField field;
 VFQuest quest;
 char notice[VF_TEXT];
} VFState;
/* Bounded render event queue, never persisted as gameplay or emitted for a load. */
static inline void vf_scene_leaf_removed(VFState *s,int x,int y,int z,int old){
 if(old!=5&&old!=18&&old!=21&&old!=23&&old!=25)return;
 if(s->scene_event_count==VF_SCENE_EVENTS){for(int i=1;i<VF_SCENE_EVENTS;i++)s->scene_events[i-1]=s->scene_events[i];s->scene_event_count--;}
 VFSceneEvent *e=s->scene_events+s->scene_event_count++;*e=(VFSceneEvent){{x,y,z},old,++s->scene_seq};
}
#endif

