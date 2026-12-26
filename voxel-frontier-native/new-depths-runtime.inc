/* Standalone current Go Depths state machine. Call only for exact-world saves. */
#ifndef VF_NEW_DEPTHS_RUNTIME
#define VF_NEW_DEPTHS_RUNTIME
#include "qa/legacy-depths-browser.h"
typedef struct { double x,y,z; } NDVec;
typedef struct {NDVec back;double yaw;int visited,has_back,ready,defeated,reward,discovered;} NDProgress;
typedef int (*NDBox)(void *, NDVec,double,double);
typedef int (*NDWet)(void *, NDVec);
typedef int (*NDBag)(void *, const char *const *,int,int);
typedef NDVec (*NDSpawn)(void *);
typedef struct {LDWorld world;void *ctx;NDBox box;NDWet wet;NDBag bag;NDSpawn spawn;} NDEnv;
enum { ND_FAIL,ND_ARRIVED,ND_RETURNED,ND_SEALS,ND_READY,ND_REWARD,ND_FINISHED,ND_FULL,ND_FIGHT };
typedef struct {BTPos anchor;double activation,range,leash,radius,height,hp;const char *loot;} NDEncounter;
static const NDEncounter nd_encounters[4]={
 {{4161,30,-4},4150,17,5,.43,1.72,16,"ember_core"},
 {{4161,30,4},4150,17,5,.30,1.84,14,"bone_shard"},
 {{4177,30,0},4168,15,5,.36,1.98,21,"basalt_seal"},
 {{4189,30,0},4181,15,6,.55,2.45,36,"warden_heart"}
};
static inline NDVec nd_center(BTPos q){return (NDVec){q.x+.5,q.y+.01,q.z+.5};}
static inline BTPos nd_gate(void){return (BTPos){4110,30,0};}
static inline BTPos nd_entry(void){return (BTPos){4112,30,0};}
static inline BTPos nd_altar(LDWorld w){return ld_at(ld_fort(w),(BTPos){4192,30,0});}
static inline BTPos nd_loot(LDWorld w){return ld_at(ld_fort(w),(BTPos){4200,30,0});}
static inline BTPos nd_checkpoint(LDWorld w){return ld_at(ld_fort(w),(BTPos){4148,30,0});}
static inline int nd_in(LDWorld w,NDVec p){return isfinite(p.x)&&isfinite(p.z)&&p.x>=4096&&p.x<4864&&p.z>=-384&&p.z<384&&ld_contains(w,(int)floor(p.x),(int)floor(p.z));}
static inline int nd_eq(BTPos a,BTPos b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static inline int nd_fixed(LDWorld w,BTPos p){
 if(!ld_contains(w,p.x,p.z))return 0;
 if(p.x>=4109&&p.x<=4113&&abs(p.z)<=1&&p.y>=29&&p.y<=32)return 1;
 BTPos a=nd_altar(w),b=nd_loot(w);
 return p.y>=29&&p.y<=32&&((p.x==a.x&&p.z==a.z)||(p.x==b.x&&p.z==b.z));
}
static inline int nd_safe(const NDEnv *e,NDVec p){
 if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||p.x< -2047.71||p.x>=2047.71||p.z< -2047.71||p.z>=2047.71||p.y<1||p.y>71)return 0;
 return !e->box(e->ctx,p,.29,1.8)&&e->box(e->ctx,(NDVec){p.x,p.y-.12,p.z},.29,1.8)&&
   !e->wet(e->ctx,p)&&!e->wet(e->ctx,(NDVec){p.x,p.y+.65,p.z})&&!e->wet(e->ctx,(NDVec){p.x,p.y+1.62,p.z});
}
static inline NDVec nd_return_point(const NDEnv *e,const NDProgress *d){
 NDVec p=d->back;
 if(d->has_back&&isfinite(p.x)&&isfinite(p.y)&&isfinite(p.z)&&p.x>=-2048&&p.x<2048&&p.z>=-2048&&p.z<2048&&p.y>=1&&p.y<=71){
  if(nd_safe(e,p))return p;
  int x0=(int)floor(p.x),y0=(int)floor(p.y),z0=(int)floor(p.z);
  for(int r=0;r<=5;r++)for(int y=0;y<=5;y++)for(int z=-r;z<=r;z++)for(int x=-r;x<=r;x++){
   if(lc_max(abs(x),abs(z))!=r)continue;
   for(int sign=1;sign>=-1;sign-=2){NDVec q=nd_center((BTPos){x0+x,y0+sign*y,z0+z});if(nd_safe(e,q))return q;}
  }
 }
 return e->spawn(e->ctx);
}
static inline int nd_enter(const NDEnv *e,NDProgress *d,NDVec *p,double *yaw){
 NDVec next=nd_center(nd_entry());
 if(nd_in(e->world,*p)||!nd_in(e->world,next)||e->box(e->ctx,next,.29,1.8))return ND_FAIL;
 d->back=*p;d->yaw=isfinite(*yaw)?*yaw:0;d->visited=d->has_back=1;
 *p=next;*yaw=1.5707963267948966;return ND_ARRIVED;
}
static inline int nd_leave(const NDEnv *e,NDProgress *d,NDVec *p,double *yaw){
 if(!nd_in(e->world,*p))return ND_FAIL;
 *p=nd_return_point(e,d);*yaw=d->yaw;d->has_back=0;d->yaw=0;return ND_RETURNED;
}
static inline int nd_gate_use(const NDEnv *e,NDProgress *d,BTPos hit,NDVec *p,double *yaw){
 if(!nd_in(e->world,*p))return nd_enter(e,d,p,yaw);
 return nd_eq(hit,nd_gate())?nd_leave(e,d,p,yaw):ND_FAIL;
}
static inline int nd_near(NDVec p,BTPos q,double r){
 NDVec n=nd_center(q);return fabs(p.y-n.y)<=6&&hypot(p.x-n.x,p.z-n.z)<=r;
}
static inline int nd_discover(LDWorld w,NDProgress *d,NDVec p){
 if(d->discovered)return 0;
 if(d->ready||d->defeated||d->reward||(d->visited&&nd_in(w,p)&&(nd_near(p,nd_checkpoint(w),14)||nd_near(p,nd_altar(w),16)))){
  d->discovered=1;return 1;
 }
 return 0;
}
static inline int nd_altar_use(const NDEnv *e,NDProgress *d,NDVec p,BTPos hit){
 if(!d->visited||!nd_in(e->world,p)||!nd_eq(hit,nd_altar(e->world)))return ND_FAIL;
 nd_discover(e->world,d,p);
 if(d->reward)return ND_FINISHED;
 if(d->defeated){
  static const char *const reward[]={"depths_blade"};
  if(!e->bag(e->ctx,reward,1,1))return ND_FULL;
  d->reward=1;return ND_REWARD;
 }
 if(d->ready)return ND_FIGHT;
 static const char *const seals[]={"ember_core","bone_shard","basalt_seal"};
 if(!e->bag(e->ctx,seals,3,0))return ND_SEALS;
 d->ready=1;return ND_READY;
}
static inline int nd_can_wake(LDWorld w,const NDProgress *d,NDVec p,int i){
 if(i<0||i>3||!nd_in(w,p)||(i==3&&(!d->visited||!d->ready||d->defeated)))return 0;
 const NDEncounter *s=&nd_encounters[i];LDFort f=ld_fort(w);
 NDVec a=nd_center(ld_at(f,s->anchor)),c=nd_center(ld_at(f,(BTPos){4148,30,0}));
 double dx=p.x-c.x,dz=p.z-c.z;
 double local_x=4148.5+(f.turn==0?dx:f.turn==1?dz:f.turn==2?-dx:-dz);
 double x=p.x-a.x,y=p.y-(a.y+.025),z=p.z-a.z;
 return local_x>=s->activation&&sqrt(x*x+y*y+z*z)<=s->range;
}
/* Caller checks total occupancy, encounter cooldown, AFK and existing mob. */
static inline int nd_spawn_candidate(LDWorld w,int i,int j,NDVec *pos,double *yaw){
 static const int offset[][2]={{0,0},{0,2},{0,-2},{2,0},{-2,0},{2,2},{-2,-2}};
 if(i<0||i>=4||j<0||j>=7)return 0;
 BTPos a=nd_encounters[i].anchor;
 LDFort f=ld_fort(w);
 BTPos nearby=ld_at(f,(BTPos){a.x-1,a.y,a.z}),at=ld_at(f,a);
 *yaw=atan2(nearby.x-at.x,nearby.z-at.z);
 a.x+=offset[j][0];a.z+=offset[j][1];*pos=nd_center(ld_at(f,a));pos->y=a.y+.035;
 return 1;
}
static inline const char *nd_kill(LDWorld w,NDProgress *d,NDVec p,NDVec mob,int i,double rest[4]){
 if(i<0||i>3||!nd_in(w,mob))return NULL;
 rest[i]=i==3?18:42;
 if(i==3&&nd_in(w,p)&&d->visited&&d->ready&&!d->defeated)d->defeated=1;
 return nd_encounters[i].loot;
}
#endif
