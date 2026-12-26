#if !defined(_WIN32) && !defined(VF_VITA) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 700
#endif
#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>
#include "solo.h"
#if defined(VF_CORE_ENTRY) && !defined(VF_CPP_CORE)
#define VF_CPP_CORE 1
#endif
#ifdef VF_CPP_CORE
#include "vf-core-api.h"
#endif
#include "native-settings.inc"
#ifndef VF_VITA
#include "net.h"
#include "move-predict.inc"
#endif

#ifdef VF_VITA
#include <psp2/io/stat.h>
enum { SW=320, SH=180 };
#else
enum { SW=480, SH=270 };
#endif
enum { DIAM=11, SPAN=DIAM*16, CELLS=64*SPAN*SPAN };
static uint8_t map[CELLS], chunk[VF_CHUNK], upper[SPAN*SPAN];
#ifdef VF_CPP_CORE
static VFCoreLamp lamps[160];
#else
static struct {int x,y,z,b;} lamps[160];
#endif
static int lamp_count;
static uint32_t frame[SW*SH];
static float depth[SW*SH];
static int minx,minz,loaded,active_chunk_radius=3;
static int eye_enabled,eye_ready,iso_enabled;
#ifndef VF_VITA
static uint8_t ready_chunks[DIAM*DIAM];
static VFMovePredictor predictor;
static VFMovePose coop_camera;
static int coop_camera_ready;
#endif
static uint64_t drawn_rev;
static VFState state;
static float hint_yaw;
static int zone=0; // 0 title, 1 solo, 2 invite, 3 connecting, 4 co-op, 5 new, 6 worlds
static char join_text[160], seed_text[11], save_name[2048];
#ifndef VF_VITA
static int join_probe,join_cancelled,join_phase,join_fresh;
#ifdef __ANDROID__
static const int join_direct=0;
#else
static int join_direct;
#endif
static const char *join_phase_label(int phase){
 switch(phase){
 case VN_RELAY_CHECKING:return "Проверяю связь с комнатой…";
 case VN_RELAY_ONLINE:return "Ведущий на связи. Мир сохранён у ведущего.";
 case VN_RELAY_ELECTING:return "Выбирается устройство-хозяин. Проверь связь ещё раз.";
 case VN_RELAY_OFFLINE:return "Ведущий не на связи. Попроси его запустить комнату.";
 case VN_RELAY_UNREACHABLE:return join_direct?"Нет локального хоста. Запусти Go с -peer-local.":"Нет ответа от точки входа. Проверь интернет.";
 case VN_RELAY_RESUMING:return "Восстанавливаю тот же профиль…";
 default:return join_direct?"Локальный DirectPlay на этом компьютере.":"Комната от ведущего. Нужен гостевой код или ссылка.";
 }
}
#endif

static VFWorldEntry world_entries[128];
static int world_count,world_page;
#include "room-profile.inc"
static int show_journal,slot,chat_open;
static char chat_edit[VF_CHAT_TEXT],chat_result[VF_TEXT];
static VFChat solo_chat[VF_CHAT_HISTORY];static int solo_chat_count,chat_skip,chat_prefill_slash;
static uint64_t chat_seen_seq,chat_preview_until;
#ifdef __ANDROID__
static int autojump=1;
#else
static int autojump;
#endif
static int mode_chunk(int x,int z,uint8_t *dst){
#ifndef VF_VITA
 if(zone==4)return vn_chunk(x,z,dst);
#endif
 return vf_chunk(x,z,dst);
}
static void mode_state(VFState *s){
#ifndef VF_VITA
 if(zone==4){vn_state(s);return;}
#endif
 vf_state(s);
}
static int quest_tab;
static int mode_action(int k,const char *id,int from,int to,char *msg){
#ifndef VF_VITA
 if(zone==4)return vn_action(k,id,from,to,msg);
#endif
 return vf_action(k,id,from,to,msg);
}
static char status[256];
static double status_until;
typedef struct { float x,y,z; } V;
typedef struct { float t; int block,x,y,z,axis; } Hit;
static const uint32_t colors[80]={
 0,0x74964e,0x835c43,0x92959c,0x815630,0x4b763c,0xd4bf88,0xb58d54,
 0x85898d,0x5c6166,0xa5856f,0xc5ad54,0x6bbcb9,0xbd8058,0x5d646d,0x9a6741,
 0x407e9b,0xe8eceb,0x375e4c,0x548846,0xdbccb0,0x95a758,0x937969,0x768d45,
 0x775458,0xd88fa2,0xbb8a68,0xbd7663,0x9cd0d5,0x64a874,0xdac468,0x9a663e,
 0x9c734a,0x80a653,0x989f55,0x799f50,0x89a457,0x7c9651
};
static int floordiv(int n) {return n>=0?n/16:(n-15)/16;}
static inline int offset(int x,int y,int z){return (y*SPAN+z)*SPAN+x;}
static inline int voxel(int x,int y,int z) {
 unsigned lx=(unsigned)(x-minx),lz=(unsigned)(z-minz);
 unsigned edge=(unsigned)(DIAM/2-active_chunk_radius)*16;
 unsigned width=SPAN-2*edge;
 if(lx-edge>=width||lz-edge>=width||(unsigned)y>=64) return 0;
 return map[offset((int)lx,y,(int)lz)];
}
static void refill(void) {
 int a=(floordiv((int)floor(state.x))-DIAM/2)*16;
 int b=(floordiv((int)floor(state.z))-DIAM/2)*16;
 int radius=settings_radius(eye_enabled,iso_enabled);
 if(loaded&&a==minx&&b==minz&&drawn_rev==state.revision&&active_chunk_radius==radius)return;
 minx=a;minz=b;active_chunk_radius=radius;
 int from=DIAM/2-radius,to=DIAM/2+radius;
#ifndef VF_VITA
 memset(ready_chunks,0,sizeof(ready_chunks));
#endif
 for(int z=from;z<=to;z++)for(int x=from;x<=to;x++){
  int have=mode_chunk(a/16+x,b/16+z,chunk);
#ifndef VF_VITA
  ready_chunks[z*DIAM+x]=(uint8_t)have;
#endif
  if(!have)memset(chunk,0,sizeof(chunk));
  for(int h=0;h<64;h++)for(int row=0;row<16;row++)
   memcpy(map+offset(x*16,h,z*16+row),chunk+(h*16+row)*16,16);
 }
#ifdef VF_CPP_CORE
 lamp_count=vf_core_scan_cache(map,sizeof(map),SPAN,from*16,(to+1)*16,minx,minz,upper,sizeof(upper),lamps,160);
 if(lamp_count<0){lamp_count=0;memset(upper,0,sizeof(upper));}
#else
 /* Sweep contiguous chunk rows instead of cache-strided vertical samples.
    Track columns with lamps, then gather them in the original stable order. */
 uint8_t lamp_columns[SPAN*SPAN]={0};
 lamp_count=0;memset(upper,0,sizeof(upper));
 const int lo=from*16,hi=(to+1)*16;
 for(int h=0;h<64;h++)for(int z=lo;z<hi;z++){
  const uint8_t *row=map+offset(0,h,z);uint8_t *top=upper+z*SPAN,*lit=lamp_columns+z*SPAN;
  for(int x=lo;x<hi;x++){
   int bl=row[x];
   if(bl&&bl!=16&&!(bl>=38&&bl<=44)&&bl!=45&&bl!=55&&!(bl>=30&&bl<=37))top[x]=(uint8_t)h;
   if(bl==45||bl==55)lit[x]=1;
  }
 }
 for(int z=lo;z<hi&&lamp_count<160;z++)for(int x=lo;x<hi&&lamp_count<160;x++)if(lamp_columns[z*SPAN+x])for(int h=0;h<64&&lamp_count<160;h++){
  int bl=map[offset(x,h,z)];
  if(bl==45||bl==55){lamps[lamp_count].x=minx+x;lamps[lamp_count].y=h;lamps[lamp_count].z=minz+z;lamps[lamp_count++].b=bl;}
 }
#endif
 loaded=1;drawn_rev=state.revision;
}
#ifndef VF_VITA
static int motion_voxel(int x,int y,int z){
 if(y<0)return -1;
 if(y>=64)return 0;
 unsigned lx=(unsigned)(x-minx),lz=(unsigned)(z-minz);
 if(lx>=SPAN||lz>=SPAN||!ready_chunks[(lz/16)*DIAM+lx/16])return -1;
 return map[offset((int)lx,y,(int)lz)];
}
#endif
static float clip(float x,float a,float b){return fminf(b,fmaxf(a,x));}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static uint32_t rgb(int r,int g,int b){return 0xff000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)b;}
static uint32_t lerp_color(uint32_t a,uint32_t b,float t) {
 int ar=(a>>16)&255,ag=(a>>8)&255,ab=a&255,br=(b>>16)&255,bg=(b>>8)&255,bb=b&255;
 return rgb(ar+(int)((br-ar)*t),ag+(int)((bg-ag)*t),ab+(int)((bb-ab)*t));
}
static inline uint32_t hash3(int x,int y,int z) {
 uint32_t h=(uint32_t)x*374761393u ^ (uint32_t)y*668265263u ^ (uint32_t)z*2246822519u;
 h=(h^(h>>13))*1274126177u;
 return h^(h>>16);
}
static int shape_box(int b,int part,V *lo,V *hi) {
 *lo=(V){0,0,0};*hi=(V){1,1,1};
 if(b>=38&&b<=44)hi->y=(45-b)/9.f;
 if(b>=80&&b<128&&(b-80)%8<=6){
  int s=(b-80)%8;
  if(s==2)return !part;
  if(!part){if(s==1)lo->y=.5f;else hi->y=.5f;return 1;}
  lo->y=.5f;
  if(s==3)lo->x=.5f;else if(s==4)hi->x=.5f;else if(s==5)lo->z=.5f;else if(s==6)hi->z=.5f;else return 0;
  return 1;
 }
 if(part)return 0;
 if(b==45){*lo=(V){.39f,0,.39f};*hi=(V){.61f,.67f,.61f};}
 if(b==55){*lo=(V){.28f,0,.28f};*hi=(V){.72f,.8f,.72f};}
 if(b>=46&&b<=53){int s=(b-46)%4;if(s==0||s==3){lo->z=.04f;hi->z=.16f;}else{lo->x=.04f;hi->x=.16f;}}
 if(b==31||b==32){*lo=(V){.065f,0,.076f};*hi=(V){.935f,.83f,.924f};}
 if(b>=30&&b<=37&&b!=31&&b!=32){*lo=(V){.20f,0,.20f};*hi=(V){.80f,b>=35?.40f:.8f,.80f};}
 return 1;
}
/* Detail pieces use the offsets from web/render.js and web/lantern.js.
 * Their render-only materials are never written into chunks. */
static int detail_box(int b,int part,V *lo,V *hi,int *material){
 *material=b;
 if(b!=45&&b!=55)return shape_box(b,part,lo,hi);
 typedef struct {float x,y,z,w,h,d;int mat;} Piece;
 static const Piece torch[]={
  {.44f,0,.44f,.12f,.55f,.12f,4},{.395f,.45f,.395f,.21f,.095f,.21f,130},
  {.415f,.545f,.415f,.17f,.13f,.17f,45},{.455f,.675f,.455f,.09f,.065f,.09f,45}
 };
 static const Piece lantern[]={
  {.24f,0,.24f,.52f,.11f,.52f,130},{.30f,.11f,.30f,.40f,.09f,.40f,130},
  {.335f,.20f,.335f,.33f,.32f,.33f,55},
  {.29f,.18f,.29f,.05f,.38f,.05f,130},{.29f,.18f,.66f,.05f,.38f,.05f,130},
  {.66f,.18f,.29f,.05f,.38f,.05f,130},{.66f,.18f,.66f,.05f,.38f,.05f,130},
  {.24f,.52f,.24f,.52f,.10f,.52f,130},{.34f,.62f,.34f,.32f,.07f,.32f,130},
  {.36f,.69f,.47f,.05f,.16f,.06f,130},{.59f,.69f,.47f,.05f,.16f,.06f,130},
  {.36f,.83f,.47f,.28f,.05f,.06f,130}
 };
 if(part>=(b==45?(int)(sizeof(torch)/sizeof(*torch)):(int)(sizeof(lantern)/sizeof(*lantern))))return 0;
 Piece v=(b==45?torch:lantern)[part];
 *lo=(V){v.x,v.y,v.z};*hi=(V){v.x+v.w,v.y+v.h,v.z+v.d};*material=v.mat;return 1;
}
static int ray_box(V o,V d,V lo,V hi,float *t,int *axis) {
 float a=0,b=1e6f;
 float orig[3]={o.x,o.y,o.z},dir[3]={d.x,d.y,d.z},low[3]={lo.x,lo.y,lo.z},high[3]={hi.x,hi.y,hi.z};
 for(int k=0;k<3;k++){
  if(fabsf(dir[k])<1e-8f){if(orig[k]<low[k]||orig[k]>high[k])return 0;continue;}
  float u=(low[k]-orig[k])/dir[k],v=(high[k]-orig[k])/dir[k];
  if(u>v){float tmp=u;u=v;v=tmp;}
  if(u>a){a=u;*axis=k;}
  if(v<b)b=v;
  if(b<a)return 0;
 }
 *t=a;return 1;
}
static inline int water(int b){return b==16||(b>=38&&b<=44);}
static int shoot_crop(V o,V d,int b,float enter,float *distance){
 float h=b>=35?.4f:.85f;
 float best=1e9f;
 for(int side=0;side<2;side++){
  float den=d.x+(side?d.z:-d.z);
  if(fabsf(den)<1e-7f)continue;
  float t=((side?1.f:0.f)-o.x-(side?o.z:-o.z))/den;
  if(t<enter-.0003f||t>=best)continue;
  float x=o.x+d.x*t,y=o.y+d.y*t;
  if(x<.08f||x>.92f||y<0||y>h)continue;
  float cell=floorf(x*4),v=y/h;
  float u=(x*4-cell-.5f)*2-sinf(cell*2+v*3)*.16f;
  int grain=b==30||b==35;
  if(v>.92f-.055f*fmodf(cell,3))continue;
  if(fabsf(u)<.16f){best=t;continue;}
  for(int k=0;k<3;k++){
   float a=grain?.48f:.20f,end=grain?.94f:.87f;
   float m=(v-(a+(end-a)*k/4.f))/(grain?.22f:.35f);
   float width=(grain?.30f:.45f)*(1-fabsf(m*2-1));
   int dir=((k+(int)cell)&1)?1:-1;
   if(m>0&&m<1&&fabsf(u-dir*m*(grain?.41f:.85f))<width+.04f){best=t;break;}
  }
 }
 if(best>=1e8f)return 0;
 *distance=best;return 1;
}
#include "scene-native.inc"
static int browser_chunk_visible(V o,int x,int z);
static float view_far;
static Hit ray(V o,V d,Hit glass[3],int *layers) {
 int x=(int)floorf(o.x),y=(int)floorf(o.y),z=(int)floorf(o.z);
 int ix=d.x>0?1:-1,iy=d.y>0?1:-1,iz=d.z>0?1:-1;
 float ux=fabsf(1.f/d.x),uy=fabsf(1.f/d.y),uz=fabsf(1.f/d.z);
 float nx=fabsf(d.x)<1e-8f?1e8f:ux*(ix>0?x+1-o.x:o.x-x);
 float ny=fabsf(d.y)<1e-8f?1e8f:uy*(iy>0?y+1-o.y:o.y-y);
 float nz=fabsf(d.z)<1e-8f?1e8f:uz*(iz>0?z+1-o.z:o.z-z);
 int here=voxel(x,y,z);
 float t=0;int a=1,seen_water=water(here)&&(water(voxel(x,y+1,z))||o.y-y<(here==16?.94f:(45-here)/9.f)),first=1;
 *layers=0;
 const unsigned edge=(unsigned)(DIAM/2-active_chunk_radius)*16,width=SPAN-2*edge;
 const float ray_limit=view_far+24.f;const int lids=scene_lid_count;
 int entered=0;
 for(int i=0;i<340&&t<ray_limit;i++){
  unsigned lx=(unsigned)(x-minx),lz=(unsigned)(z-minz);
  int inside=lx-edge<width&&lz-edge<width;
  /* A straight ray cannot re-enter a convex loaded XZ square after leaving
     it. Outside is always transparent; avoid dozens of empty DDA steps. */
  if(!inside&&entered)break;
  if(inside)entered=1;
  int b=inside&&(unsigned)y<64?map[offset((int)lx,y,(int)lz)]:0;
  if(lids&&!first&&inside&&!b&&y>0){
   int below=voxel(x,y-1,z);Hit lid;
   if((below==31||below==32)&&scene_chest_angle(x,y-1,z)>.001f&&
      scene_chest_ray((V){o.x-x,o.y-y+1,o.z-z},d,x,y-1,z,below,1,t,fminf(nx,fminf(ny,nz)),&lid))return lid;
  }
  if(!first&&b&&!(seen_water&&water(b))&&browser_chunk_visible(o,x,z)){
   Hit h={t,b,x,y,z,a};
   int crop=b==30||(b>=33&&b<=37);
   if(crop){
    if(shoot_crop((V){o.x-x,o.y-y,o.z-z},d,b,t,&h.t)){h.axis=1;return h;}
   }else{
    int valid=1;
    if(b==31||b==32)valid=scene_chest_ray((V){o.x-x,o.y-y,o.z-z},d,x,y,z,b,0,t,fminf(nx,fminf(ny,nz)),&h);
    else if(water(b)||(b>=45&&b<=53)||(b>=80&&b<128)||b==55){
     float best=1e6f;int axis=a,paint=b,mat=b;V lo,hi,v={o.x-x,o.y-y,o.z-z};
     for(int k=0;detail_box(b,k,&lo,&hi,&mat);k++){
      if(water(b)&&water(voxel(x,y+1,z)))hi.y=1;
      float q;int ax=a;
      if(ray_box(v,d,lo,hi,&q,&ax)&&q<best&&q+.0003f>=t){best=q;axis=ax;paint=mat;}
     }
     valid=best<view_far+24.f;h.t=best;h.axis=axis;h.block=paint;
    }
    if(valid){
     if(b==28||water(b)){
      if(water(b))seen_water=1;
      if(*layers<3)glass[(*layers)++]=h;
     }else return h;
    }
   }
  }
  first=0;
  if(nx<=ny&&nx<=nz){x+=ix;t=nx;nx+=ux;a=0;}
  else if(ny<=nz){y+=iy;t=ny;ny+=uy;a=1;}
  else{z+=iz;t=nz;nz+=uz;a=2;}
  if(y<0||(y>=64&&d.y>0))break;
 }
 return (Hit){100,0,0,0,0,0};
}
#include "view-browser.inc"
#include "actors-browser.inc"
static uint32_t material(int b,int axis) {
 if(b==1&&axis!=1)return 0x8c6a4c;
 if(water(b))return 0x438a9e;
 if(b==45||b==55||b==58)return 0xf2bd65;
 if(b==56)return 0x604249;
 if(b==57)return 0x65434a;
 if(b==59)return 0xf47732;
 if(b==60)return 0x9463b3;
 if(b==61)return 0xd78a60;
 if(b==62)return 0xb94f3e;
 if(b>=46&&b<=53)return 0x864e37;
 if(b==65||b==66)return 0x819579;
 if(b==68)return 0x6e5347;
 if(b>=69&&b<=72)return 0xb38b60;
 if(b>=80&&b<128)return b<88?0x8d9294:0xb88d56;
 return b<80&&colors[b]?colors[b]:0x7c747a;
}
/* Particles have fixed horizontal world coordinates; terrain and roof
   occlusion are applied before drawing and against the ray depth buffer. */
static void precipitation(V o,V f,V r,V u){
 int snow=state.weather==VF_SNOW;
 int cx=(int)floorf(o.x),cz=(int)floorf(o.z);
 double travel=fmod(state.time*(snow?2.:13.),22.);
 for(int dz=-13;dz<=13;dz++)for(int dx=-13;dx<=13;dx++){
  int bx=cx+dx,bz=cz+dz,lx=bx-minx,lz=bz-minz;
  if((unsigned)lx>=SPAN||(unsigned)lz>=SPAN||dx*dx+dz*dz>185)continue;
  uint32_t h=hash3(bx,277,bz);
  if(snow&&(h&3)==0)continue;
  float y=(float)(floorf(o.y/11)*11-8+fmod(44+(double)(h>>16)*22/65536.-travel,22.));
  if((float)upper[lz*SPAN+lx]+1.f>y)continue;
  V delta={bx+((h>>5)&255)/256.f-o.x,y-o.y,bz+((h>>13)&255)/256.f-o.z};
  float z=dot(delta,f);if(z<.85f||z>24)continue;
  float scale=SH/(2*view_half*z);
  int x=(int)(SW*.5f+scale*dot(delta,r)),sy=(int)(SH*.5f-scale*dot(delta,u));
  int len=snow?SDL_min(3,1+(int)(scale*.023f)):SDL_min(17,3+(int)(scale*.14f));
  for(int i=0;i<len;i++){
   int a=x+(snow?0:i/4),b=sy+i;
   if((unsigned)a>=SW||(unsigned)b>=SH)continue;
   int k=b*SW+a;
   if(depth[k]>z)frame[k]=lerp_color(frame[k],snow?0xeff6ff:0xaacddd,snow?.72f:.53f);
  }
 }
}
#include "iso-browser.inc"
#include "eye-browser.inc"
#include "combat-render.inc"
#include "combat-native.inc"
static VFCombatFeedback combat_feedback;
static int fast_3d=NS_DEVICE_LOW;
static uint64_t eye_last;
static uint32_t eye_pixels[220*104];
static float eye_depths[220*104];
static int eye_world_read(void *ctx,int x,int y,int z){
 (void)ctx;
#ifndef VF_VITA
 return motion_voxel(x,y,z);
#else
 unsigned lx=(unsigned)(x-minx),lz=(unsigned)(z-minz);
 if(lx>=SPAN||lz>=SPAN)return -1;
 return voxel(x,y,z);
#endif
}
static int eye_actor_kind(int t){
 if(t==1)return EYE_ZOMBIE;
 if(t==2)return EYE_PIG;
 if(t==3)return EYE_SHEEP;
 if(t==5)return EYE_DROP;
 if(t==6)return EYE_PLAYER;
 return EYE_VILLAGER;
}
static void eye_world(float yaw,float pitch){
 hint_yaw=yaw;
 EyeCamera camera={state.x,state.y,state.z,yaw,pitch,state.eye,0};
#ifndef VF_VITA
 if(zone==4&&coop_camera_ready){
  camera.x=coop_camera.x;camera.y=coop_camera.y;camera.z=coop_camera.z;
  camera.eye=coop_camera.crouch?1.27:1.62;
 }
#endif
 VFVisualSky sky=vf_sky_prepare(state.time,state.weather,state.dimension,state.biome);
 double dx=camera.x-16*floor(camera.x/16),dz=camera.z-16*floor(camera.z/16);
 double eye_range=user_settings[NS_LOW]?16+fmin(fmin(dx,16-dx),fmin(dz,16-dz)):36;
 EyeSettings s={.aspect=(double)SW/SH,.day=sky.daylight,.fog={sky.fog.r,sky.fog.g,sky.fog.b},.range=eye_range,.fov=user_settings[NS_FOV],
  .held_lantern=!strcmp(state.bag[slot].id,"expedition_lantern"),.held_torch=!strcmp(state.bag[slot].id,"torch"),
  .target=state.target,.tx=state.tx,.ty=state.ty,.tz=state.tz,.bobber=state.fishing,.biting=state.bite,
  .bobpos={state.bob_x,state.bob_y,state.bob_z}};
 eye_view_size(SW,SH,user_settings[NS_LOW],&s.w,&s.h);
 EyeActor actors[VF_ACTORS];int n=0;
 for(int pass=0;pass<2;pass++)for(int i=0;i<state.actor_count&&n<VF_ACTORS;i++){
  VFActor a=state.actors[i];if((a.type==5)!=pass||a.type==17||a.type==18)continue;
  actors[n++]=(EyeActor){{a.x,a.y,a.z},eye_actor_kind(a.type)};
 }
 eye_draw((EyeWorld){eye_world_read,NULL},&camera,&s,actors,n,eye_pixels,eye_depths);
 float sy=sinf(yaw),cy=cosf(yaw),sp=sinf(pitch),cp=cosf(pitch);
 V f={sy*cp,sp,cy*cp},r={cy,0,-sy},u={-sy*sp,cp,-cy*sp};
 for(int y=0;y<SH;y++){
  VFVisualRGB row=vf_sky_row(&sky,((float)y+.5f)/SH);
  float vv=(.5f-((float)y+.5f)/SH)*2*view_half;
  for(int x=0;x<SW;x++){
   int q=(y*s.h/SH)*s.w+x*s.w/SW,k=y*SW+x;
   depth[k]=eye_depths[q];
   if(eye_pixels[q])frame[k]=eye_pixels[q];
   else{
    float hh=(((float)x+.5f)/SW-.5f)*(2*view_half*SW/SH);
    frame[k]=vf_sky_ray(&sky,row,f.x+u.x*vv+r.x*hh,f.y+u.y*vv+r.y*hh,f.z+u.z*vv+r.z*hh);
   }
  }
 }
 combat_render(&(VFCombatCam){{(float)camera.x,(float)(camera.y+camera.eye),(float)camera.z},f,r,u,SH/(2*view_half),0},1);
 eye_ready=1;
}
typedef struct {uint32_t pix;float dist;} RenderScratch;
typedef struct {
 V o,f,r,u;VFVisualSky sky;
 float cloud_drift;int draw_clouds,sw,sh,scratch;
 RenderScratch *sample;
} VFRenderJob;
static void render_rows(const VFRenderJob *job,int begin,int end){
 const V o=job->o,f=job->f,r=job->r,u=job->u;
 const VFVisualSky *sky=&job->sky;
 const float cloud_drift=job->cloud_drift;
 const int draw_clouds=job->draw_clouds,sw=job->sw,sh=job->sh,scratch=job->scratch;
 RenderScratch *sample=job->sample;
 for(int j=begin;j<end;j++){
  float row_center=(float)j+.5f;
  float v=(.5f-row_center/sh)*2*view_half;
  V row={f.x+u.x*v,f.y+u.y*v,f.z+u.z*v};
  VFVisualRGB skyrow=vf_sky_row(sky,row_center/sh);
  for(int i=0;i<sw;i++){
   float h=(((float)i+.5f)/sw-.5f)*(2*view_half*SW/SH);
   V d={row.x+r.x*h,row.y,row.z+r.z*h};
   Hit glass[3];int layers=0;Hit hit=ray(o,d,glass,&layers);
   uint32_t c=hit.block?browser_surface(sky,o,d,hit):view_quality>=3?cinema_sky(sky,skyrow,d):vf_sky_ray(sky,skyrow,d.x,d.y,d.z);
   float cloud_t;uint32_t cloud_color;
   float cloud_limit=hit.block?hit.t:145.f,cloud_end_y=o.y+d.y*cloud_limit;
   if(draw_clouds&&((o.y>=58||cloud_end_y>=58)&&(o.y<=63||cloud_end_y<=63))&&
      scene_cloud_ray(o,d,cloud_drift,cloud_limit,&cloud_t,&cloud_color)){
    c=lerp_color(0x273847,cloud_color,.35f+.65f*sky->daylight);hit=(Hit){cloud_t,0,0,0,0,0};
   }
   if(hit.block&&hit.t<5.3f&&state.target&&hit.x==state.tx&&hit.y==state.ty&&hit.z==state.tz){
    float bx=fracf(o.x+hit.t*d.x),by=fracf(o.y+hit.t*d.y),bz=fracf(o.z+hit.t*d.z);
    float a=hit.axis==0?by:bx,b=hit.axis==2?by:bz;
    if(fminf(fminf(a,1-a),fminf(b,1-b))<.014f)c=lerp_color(c,0xf5ead3,.76f);
   }
   for(int q=layers-1;q>=0;q--)c=browser_translucent(sky,o,d,glass[q],c);
   if(scratch)sample[j*sw+i]=(RenderScratch){c,hit.t};
   else{depth[j*SW+i]=hit.t;frame[j*SW+i]=c;}
  }
 }
 }
#include "render-workers.inc"
#include "cinema-bloom.inc"
static void world(float yaw,float pitch) {
 hint_yaw=yaw;
 static int atlas_ready;
 if(!atlas_ready){vf_sky_init();atlas_ready=1;}
 float sy=sinf(yaw),cy=cosf(yaw),sp=sinf(pitch),cp=cosf(pitch);
 V o={(float)state.x,(float)(state.y+state.eye),(float)state.z};
#ifndef VF_VITA
 if(zone==4&&coop_camera_ready)o=(V){(float)coop_camera.x,(float)(coop_camera.y+(coop_camera.crouch?1.27:1.62)),(float)coop_camera.z};
#endif
 V f={sy*cp,sp,cy*cp},r={cy,0,-sy},u={-sy*sp,cp,-cy*sp};
 view_quality=user_settings[NS_LOW]?0:user_settings[NS_GRAPHICS];
 float cx=fracf(o.x/16)*16,cz=fracf(o.z/16)*16;
 view_far=user_settings[NS_LOW]?16+fminf(fminf(cx,16-cx),fminf(cz,16-cz)):(float)(user_settings[NS_RANGE]*16+8);
 const int low=user_settings[NS_LOW]||fast_3d;
 int resolution=low?SDL_min(user_settings[NS_RES],75):user_settings[NS_RES];
 int sw=SW*resolution/125,sh=SH*resolution/125;
 if(low){sw=SDL_min(sw,SW/2);sh=SDL_min(sh,SH/2);}
 static RenderScratch *sample;
 static size_t capacity;
 size_t needed=(size_t)sw*sh;
 int scratch=sw!=SW||sh!=SH;
 if(scratch&&needed!=capacity){
  void *grown=realloc(sample,needed*sizeof(*sample));
  if(grown){sample=grown;capacity=needed;}
  else{scratch=0;sw=SW;sh=SH;}
 }else if(!scratch&&sample){free(sample);sample=NULL;capacity=0;}
 view_sample_pixel=view_half/sh;
 browser_projection(r,u,f);
 VFVisualSky sky=vf_sky_prepare(state.time,state.weather,state.dimension,state.biome);
 double frame_now=SDL_GetTicks64()/1000.;float cloud_drift=(float)fmod(frame_now*.25,1048576.);int draw_clouds=!low&&!state.dimension;scene_update(frame_now);browser_lights(o,r,state.bag[slot].count?state.bag[slot].id:"");
 const VFRenderJob job={o,f,r,u,sky,cloud_drift,draw_clouds,sw,sh,scratch,sample};
 render_parallel(&job);
 if(scratch)for(int j=0;j<SH;j++)for(int i=0;i<SW;i++){
  int k=j*SW+i,q=((2*j+1)*sh/(2*SH))*sw+((2*i+1)*sw/(2*SW));
  frame[k]=sample[q].pix;depth[k]=sample[q].dist;
 }
 draw_browser_actors(o,f,r,u,SH/(2*view_half));
 combat_render(&(VFCombatCam){o,f,r,u,SH/(2*view_half),0},1);
 scene_draw_leaves(o,f,r,u,SH/(2*view_half),SDL_GetTicks64()/1000.);
 if(state.weather&&sky.overcast)precipitation(o,f,r,u);
 if(view_quality>=3)cinema_bloom();
}

#include "font.h"
enum { WW=960, WH=540, OX=159, OY=41, CRAFTX=201, CRAFTY=99, CX=55,
       RESULTX=423, RESULTY=152, BAGX=201, BAGY=316, BX=60, BY=39 };
static SDL_Renderer *ren;
static SDL_Texture *screen_tex;
static VFRecipe recipe[VF_RECIPES];
static uint64_t last_w_key;
static int run_key;
static int recipe_count,grid[9],inv,selected=-1,storage_selected=-1,cycle,station,pane,focused=1;
static int recipe_book,book_page,book_group,book_afford,book_selected=-1;
typedef struct {int active,moved,kind,slot,sx,sy,x,y,amount,pane;VFStack item;} VFDrag;
static VFDrag inv_drag;
static int transfer_amount;
#ifdef VF_VITA
static float pointer_x=450,pointer_y=200;
static float axis(SDL_GameController *c,SDL_GameControllerAxis a){
 float v=(float)SDL_GameControllerGetAxis(c,a)/32768;
 return fabsf(v)>.19f?v:0;
}
#endif
#ifdef __ANDROID__
static SDL_FingerID move_id,look_id,hit_id,jump_id;
static int moving,looking,hitting,jumping_touch,touch_run,touch_crouch;
static float move_x,move_y,base_x,base_y;
#endif
static const char *friendly(const char *id) {
 static const struct {const char *id,*name;} terms[]={
  {"acacia_leaves","Листва акации"},
  {"acacia_log","Бревно акации"},
  {"acacia_planks","Акациевые доски"},
  {"acacia_slab","Акациевая плита"},
  {"acacia_stairs","Акациевая ступень"},
  {"adobe","Саман"},
  {"apple","Яблоко"},
  {"baked_potato","Печёный картофель"},
  {"bandage","Бинт"},
  {"basalt_seal","Базальтовая печать"},
  {"birch_leaves","Берёзовая листва"},
  {"birch_log","Берёзовое бревно"},
  {"birch_planks","Берёзовые доски"},
  {"birch_slab","Берёзовая плита"},
  {"birch_stairs","Берёзовая ступень"},
  {"bone_shard","Костяной осколок"},
  {"bread","Хлеб"},
  {"bucket","Ведро"},
  {"cactus","Кактус"},
  {"canvas","Парусина"},
  {"carrot","Морковь"},
  {"carrot_crop","Грядка моркови"},
  {"cherry_leaves","Вишнёвая листва"},
  {"cherry_log","Бревно вишни"},
  {"cherry_planks","Вишнёвые доски"},
  {"cherry_slab","Вишнёвая плита"},
  {"cherry_stairs","Вишнёвая ступень"},
  {"chest","Сундук"},
  {"coal","Уголь"},
  {"coal_ore","Угольная руда"},
  {"cobble","Булыжник"},
  {"cooked_fish","Жареная рыба"},
  {"cooked_meat","Жареное мясо"},
  {"copper_axe","Медный топор"},
  {"copper_ingot","Медный слиток"},
  {"copper_ore","Медная руда"},
  {"copper_pick","Медная кирка"},
  {"copper_sword","Медный меч"},
  {"depths_altar","Алтарь горна"},
  {"depths_bark","Углестебель"},
  {"depths_blade","Клинок Бездны"},
  {"depths_brick","Тёсаный базальт"},
  {"depths_cinder","Пепельная крона"},
  {"depths_gate","Камень разлома"},
  {"depths_glow","Жароцвет"},
  {"depths_lock","Порог печати"},
  {"depths_melt","Расплав"},
  {"depths_stone","Глубинный базальт"},
  {"diamond","Алмаз"},
  {"diamond_axe","Алмазный топор"},
  {"diamond_ore","Алмазная руда"},
  {"diamond_pick","Алмазная кирка"},
  {"diamond_sword","Алмазный меч"},
  {"dirt","Земля"},
  {"door","Деревянная дверь"},
  {"ember_core","Жаровое ядро"},
  {"emerald","Изумруд"},
  {"emerald_ore","Изумрудная руда"},
  {"empty_chest","Пустой сундук"},
  {"expedition_lantern","Экспедиционный фонарь"},
  {"fishing_rod","Удочка"},
  {"furnace","Печь"},
  {"glass","Стекло"},
  {"gold_axe","Золотой топор"},
  {"gold_ingot","Золотой слиток"},
  {"gold_ore","Золотая руда"},
  {"gold_pick","Золотая кирка"},
  {"gold_sword","Золотой меч"},
  {"grass","Дёрн"},
  {"iron_axe","Железный топор"},
  {"iron_ingot","Железный слиток"},
  {"iron_ore","Железная руда"},
  {"iron_pick","Железная кирка"},
  {"iron_sword","Железный меч"},
  {"leaves","Листва"},
  {"log","Дубовое бревно"},
  {"mossy_brick","Замшелые кирпичи"},
  {"mossy_stone","Замшелый камень"},
  {"oak_slab","Дубовая плита"},
  {"oak_stairs","Дубовая ступень"},
  {"planks","Дубовые доски"},
  {"plant_fiber","Растительное волокно"},
  {"potato","Картофель"},
  {"potato_crop","Грядка картофеля"},
  {"raw_fish","Свежая рыба"},
  {"raw_meat","Сырое мясо"},
  {"roof_tile","Черепица"},
  {"sand","Песок"},
  {"snow","Снег"},
  {"spruce_leaves","Хвоя"},
  {"spruce_log","Еловое бревно"},
  {"spruce_planks","Еловые доски"},
  {"spruce_slab","Еловая плита"},
  {"spruce_stairs","Еловая ступень"},
  {"stick","Палка"},
  {"stone","Камень"},
  {"stone_axe","Каменный топор"},
  {"stone_pick","Каменная кирка"},
  {"stone_slab","Каменная плита"},
  {"stone_stairs","Каменная ступень"},
  {"stone_sword","Каменный меч"},
  {"survey_compass","Полевой компас"},
  {"torch","Факел"},
  {"vine","Лиана"},
  {"warden_heart","Сердце Стража"},
  {"water_bucket","Ведро воды"},
  {"wheat","Пшеница"},
  {"wheat_crop","Посевы"},
  {"wheat_seeds","Семена пшеницы"},
  {"wood_axe","Деревянный топор"},
  {"wood_pick","Деревянная кирка"},
  {"wood_sword","Деревянный меч"},
  {"wool","Шерсть"},
  {"workbench","Верстак"},
  {"young_carrot","Ростки моркови"},
  {"young_potato","Ростки картофеля"},
  {"young_wheat","Ростки пшеницы"},

 };
 for(size_t i=0;i<sizeof(terms)/sizeof(terms[0]);i++)if(!strcmp(terms[i].id,id))return terms[i].name;
 return id;
}
static void rect(int x,int y,int w,int h,uint32_t c) {
 SDL_SetRenderDrawColor(ren,(c>>16)&255,(c>>8)&255,c&255,c>>24);
 SDL_Rect p={x,y,w,h};SDL_RenderFillRect(ren,&p);
}
static void label(int x,int y,const char *text,uint32_t c,int scale,int max_chars) {
 SDL_SetRenderDrawColor(ren,(c>>16)&255,(c>>8)&255,c&255,c>>24);
 const unsigned char *p=(const unsigned char *)text;
 for(int i=0;*p&&i<max_chars;i++){
  unsigned v=*p++;
  if(v>=0xc2&&v<=0xdf&&(*p&0xc0)==0x80)v=((v&31)<<6)|(*p++&63);
  else if(v>=0x80){while((*p&0xc0)==0x80)p++;v='?';}
  if(v<32||(v>=128&&(v<0x400||v>=0x480)))v='?';
  const unsigned short *g=glyph[v>=0x400?96+v-0x400:v-32];
  for(int j=0;j<15;j++)for(int k=0;k<8;k++)if(g[j]&(1u<<k)){
   SDL_Rect q={x+(i*8+k)*scale,y+j*scale,scale,scale};
   SDL_RenderFillRect(ren,&q);
  }
 }
}
#include "hud-font.inc"
#include "browser-icons.h"
#include "browser-title.h"
#include "browser-audio.inc"
#define ICON_COUNT (sizeof(vf_browser_icons)/sizeof(vf_browser_icons[0]))
static SDL_Texture *icon_cache[ICON_COUNT];
static int icon_index(const char *id){
 int l=0,r=ICON_COUNT;
 while(l<r){int i=(l+r)/2,q=strcmp(id,vf_browser_icons[i].id);if(q==0)return i;if(q<0)r=i;else l=i+1;}
 return -1;
}
static SDL_Texture *browser_icon(const char *id){
 int i=icon_index(id);if(i<0)return NULL;
 if(icon_cache[i])return icon_cache[i];
 unsigned w=vf_browser_icons[i].w,h=vf_browser_icons[i].h;
 if(w>160||h>120||!w||!h)return NULL;
 uint32_t pixels[160*120];unsigned at=0;
 for(unsigned j=0;j<vf_browser_icons[i].runs;j++){
  unsigned k=vf_browser_icons[i].first+j;
  unsigned count=vf_browser_icon_runs[k].n;
  if(count>w*h-at)return NULL;
  while(count--)pixels[at++]=vf_browser_icon_runs[k].pixel;
 }
 if(at!=w*h)return NULL;
 SDL_Texture *t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,(int)w,(int)h);
 if(!t)return NULL;
 if(SDL_UpdateTexture(t,NULL,pixels,(int)w*4)<0){SDL_DestroyTexture(t);return NULL;}
 SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
 SDL_SetTextureScaleMode(t,SDL_ScaleModeNearest);
 icon_cache[i]=t;return t;
}
static void browser_hand(void){
 float swing=hand_swing;
 int phase=(int)lroundf(swing*6.f);
 char hand_id[15];snprintf(hand_id,sizeof(hand_id),"vf_hand_%d",phase);
 SDL_Texture *tx=browser_icon(hand_id);
 if(!tx)return;
 float w=WW*.40f,h=w*.75f,x=WW-w,y=WH*1.02f-h;
 SDL_FRect hand={x,y,w,h};
 SDL_RenderCopyF(ren,tx,NULL,&hand);
 if(state.bag[slot].count){
  SDL_Texture *item=browser_icon(state.bag[slot].id);
  if(!item)return;
  swing=(float)phase/6;
  float a=-.05f-swing*.65f,c=cosf(a),sn=sinf(a),scale=w/160;
  float ix=x+(123-21*c+65*sn)*scale,iy=y+(108+sinf(swing*3.14159265f)*8-21*sn-65*c)*scale;
  SDL_FRect box={ix-31*scale,iy-31*scale,62*scale,62*scale};
  SDL_RenderCopyExF(ren,item,NULL,&box,a*57.2957795,NULL,SDL_FLIP_NONE);
 }
}
static void glyph_item(int x,int y,const char *id) {
 SDL_Texture *icon=browser_icon(id);
 if(icon){SDL_Rect dst={x,y,30,30};SDL_RenderCopy(ren,icon,NULL,&dst);return;}
 if(strstr(id,"pick")||strstr(id,"axe")||strstr(id,"sword")){
  for(int j=0;j<12;j++)rect(x+5+j,y+16-j,4,4,0xffa57248);
  rect(x+9,y+4,15,4,!strncmp(id,"wood",4)?0xffddab6b:0xffb7c9ce);
  rect(x+22,y+7,4,7,0xff8b989e);return;
 }
 for(int b=1;b<80;b++){
  // Existing palette: item categories receive distinct readable silhouettes.
  if((b==1&&!strcmp(id,"dirt"))||(b==4&&strstr(id,"log"))||
     (b==7&&strstr(id,"planks"))||(b==8&&(!strcmp(id,"cobble")||!strcmp(id,"stone")))||
     (b==14&&!strcmp(id,"furnace"))||(b==15&&!strcmp(id,"workbench"))||
     (b==31&&!strcmp(id,"chest"))||(b==45&&!strcmp(id,"torch"))){
   uint32_t c=material(b,1);
   rect(x+5,y+5,20,18,c|0xff000000u);
   rect(x+5,y+5,20,5,lerp_color(c,0xffffff,.26f));
   rect(x+19,y+10,6,13,lerp_color(c,0x182022,.38f));return;
  }
 }
 rect(x+10,y+8,11,12,!strcmp(id,"apple")?0xffbd6262:0xffc2a976);
}
static void box(int x,int y,int w,int h,const VFStack *s,int active) {
 rect(x,y,w,h,active?0xffe7bc65:0xff718373);
 rect(x+1,y+1,w-2,h-2,active?0xff425440:0xff293c33);
 rect(x+2,y+h-5,w-4,3,0xff161d1e);
 if(s&&s->count>0){
  glyph_item(x+2,y+2,s->id);
  if(s->count>1){char n[12];snprintf(n,sizeof(n),"%d",s->count);label(x+w-20,y+h-16,n,0xffede0c6,1,2);}
 }
}
static int grid_width(void){return station?3:2;}
static void clear_grid(void){for(int i=0;i<9;i++)grid[i]=-1;cycle=0;}
static int item_is_log(const char *v){
 return !strcmp(v,"log")||!strcmp(v,"birch_log")||!strcmp(v,"acacia_log")||!strcmp(v,"cherry_log")||!strcmp(v,"spruce_log");
}
static int valid_grid(void){
 int totals[VF_SLOTS]={0},w=grid_width();
 for(int j=0;j<w;j++)for(int k=0;k<w;k++){
  int n=grid[j*3+k];
  if(n>=0&&++totals[n]>state.bag[n].count)return 0;
 }
 return 1;
}
static int tool_pattern(const char *id){
 int kind=strstr(id,"_pick")?1:strstr(id,"_axe")?2:strstr(id,"_sword")?3:0;
 if(!kind)return 1;
 char a[10];int x0=3,y0=3,x1=0,y1=0;
 for(int j=0;j<3;j++)for(int i=0;i<3;i++)if(grid[j*3+i]>=0){x0=SDL_min(x0,i);x1=SDL_max(x1,i);y0=SDL_min(y0,j);y1=SDL_max(y1,j);}
 if(y1-y0!=2)return 0;
 int len=0;for(int j=y0;j<=y1;j++)for(int i=x0;i<=x1;i++)
   a[len++]=grid[j*3+i]<0?'.':!strcmp(state.bag[grid[j*3+i]].id,"stick")?'S':'A';
 a[len]=0;
 if(kind==1)return !strcmp(a,"AAA.S..S.");
 return !strcmp(a,"AAS");
}
static int geometry_recipe(const char *id){
 int is_slab=strstr(id,"_slab")!=NULL,is_stairs=strstr(id,"_stairs")!=NULL,is_door_recipe=!strcmp(id,"door");
 if(!strcmp(id,"bucket")){
  for(int j=0;j<2;j++)if(grid[j*3]>=0&&grid[j*3+1]<0&&grid[j*3+2]>=0&&grid[(j+1)*3+1]>=0)return 1;
  return 0;
 }
 if(!is_slab&&!is_stairs&&!is_door_recipe)return 1;
 int w=grid_width(),rows[3]={0},x_min=3,x_max=0,y_min=3,y_max=0;
 for(int j=0;j<w;j++)for(int i=0;i<w;i++)if(grid[j*3+i]>=0){
  rows[j]|=1<<i;
  x_min=SDL_min(x_min,i);x_max=SDL_max(x_max,i);y_min=SDL_min(y_min,j);y_max=SDL_max(y_max,j);
 }
 if(is_slab)return x_max-x_min==2&&y_min==y_max&&rows[y_min]==7;
 if(is_door_recipe)return x_max-x_min==1&&y_min==0&&y_max==2&&rows[0]==rows[1]&&rows[1]==rows[2];
 return rows[2]==7&&((rows[0]==1&&rows[1]==3)||(rows[0]==4&&rows[1]==6));
}
static int recipe_matches(int q){
 VFRecipe *r=&recipe[q];int w=grid_width(),seen[8]={0},n=0,cost=0;
 if(r->ingredients>8||(r->workbench&&!station))return 0;
 for(int j=0;j<r->ingredients;j++)cost+=r->cost[j].count;
 if(cost>w*w)return 0;
 for(int j=0;j<w;j++)for(int i=0;i<w;i++){
  int s=grid[j*3+i];if(s<0)continue;n++;
  if(!state.bag[s].count)return 0;
  int k;for(k=0;k<r->ingredients;k++)
   if(!strcmp(state.bag[s].id,r->cost[k].id)||(!strcmp(r->id,"planks")&&item_is_log(state.bag[s].id)))break;
  if(k>=r->ingredients||++seen[k]>r->cost[k].count)return 0;
 }
 if(n!=cost)return 0;
 if(strstr(r->id,"_axe")) {
  // Mirror is accepted; axes and picks have the same ingredient totals.
  int q0=grid[0]>=0||grid[3]>=0||grid[6]>=0?0:1;
  if(q0+1>=3)return 0;
  int a=grid[q0],b=grid[q0+1],c=grid[3+q0],d=grid[4+q0],e=grid[6+q0],f=grid[7+q0];
  if(a<0||b<0)return 0;
  return !( !strcmp(state.bag[a].id,"stick") || !strcmp(state.bag[b].id,"stick") ) &&
   ((c>=0&&d>=0&&e<0&&f>=0&&strcmp(state.bag[c].id,"stick")&&!strcmp(state.bag[d].id,"stick")&&!strcmp(state.bag[f].id,"stick"))||
   (c>=0&&d>=0&&e>=0&&f<0&&!strcmp(state.bag[c].id,"stick")&&strcmp(state.bag[d].id,"stick")&&!strcmp(state.bag[e].id,"stick")));
 }
 return tool_pattern(r->id)&&geometry_recipe(r->id);
}
static int result(int *all){
 int matches[VF_RECIPES],n=0;if(!valid_grid())return -1;
 for(int i=0;i<recipe_count;i++)if(recipe_matches(i))matches[n++]=i;
 if(all)*all=n;
 return n?matches[cycle%n]:-1;
}
static void notify(const char *s){
 snprintf(status,sizeof(status),"%s",s);
 status_until=(double)SDL_GetTicks64()/1000+2.5;
}
static void iso_cursor(float x,float y){
 iso_pointer_x=clip(x*SW/WW,0,SW-1);iso_pointer_y=clip(y*SH/WH,0,SH-1);
 iso_pointer=1;
}
static void iso_switch(float *yaw,float *pitch){
 eye_enabled=eye_ready=0;
 iso_enabled=!iso_enabled;iso_ready=0;iso_last=0;iso_pointer=0;
 if(iso_enabled){
  iso_old_yaw=*yaw;iso_old_pitch=*pitch;*pitch=-.42f;
#ifdef VF_VITA
  iso_cursor(WW*.54f,WH*.61f);
#endif
 }else{*yaw=iso_old_yaw;*pitch=iso_old_pitch;}
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(iso_enabled?SDL_FALSE:SDL_TRUE);
#endif
 notify(iso_enabled?"2.5D / Изометрия":"Вид от первого лица");
}
static void eye_switch(float *yaw,float *pitch){
 int next=!eye_enabled;
 if(iso_enabled)iso_switch(yaw,pitch);
 eye_enabled=next;eye_ready=0;
 notify(eye_enabled?"2D / От первого лица":"3D / От первого лица");
}
static void action(int cmd,const char *id,int from,int to) {
 char msg[VF_TEXT]={0};
 if(!mode_action(cmd,id,from,to,msg))notify(msg);
 else if(cmd==VA_USE||cmd==VA_CRAFT||cmd==VA_KILN_PUT)audio_sound(VF_AUDIO_USE);
 mode_state(&state);
}
static void set_inventory(int on){
 inv_drag=(VFDrag){0};inv=on;quest_tab=0;recipe_book=on;book_page=book_group=book_afford=0;book_selected=-1;last_w_key=0;run_key=0;selected=-1;storage_selected=-1;transfer_amount=0;clear_grid();
 station=on&&state.workbench;
 pane=on?state.station:VS_NONE;
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode((!on&&focused&&!iso_enabled)?SDL_TRUE:SDL_FALSE);
#else
 moving=looking=hitting=jumping_touch=touch_run=touch_crouch=0;move_x=move_y=0;
#endif
 if(!on)action(4,NULL,0,0);
}
static int click_slot(int x,int y,int top,int rows){
 if(x<BAGX||x>=BAGX+BX*9||y<top||y>=top+rows*BY)return -1;
 return (x-BAGX)/BX+9*((y-top)/BY);
}
static int backpack_index(int x,int y){
 int q=click_slot(x,y,BAGY,4);return q<0?-1:q>=27?q-27:q+9;
}
static int transfer_choice(int btn){
 int mods=SDL_GetModState();
 return (mods&KMOD_SHIFT)?2:btn==SDL_BUTTON_RIGHT?1:transfer_amount;
}
static void storage_click(int x,int y,int btn){
 int at=backpack_index(x,y),cs=-1;
 if(pane==VS_CHEST)cs=click_slot(x,y,70,state.storage_count==54?6:3);
 else if(pane==VS_KILN&&y>=136&&y<200&&x>=252&&x<711){int off=x-252;if(off%170<60)cs=off/170;}
 int qt=transfer_choice(btn);
 if(cs>=0&&cs<state.storage_count){
  if(selected>=0){
   if(pane==VS_KILN&&cs>=2)return;
   action(pane==VS_KILN?VA_KILN_PUT:qt==2?VA_CHEST_HALF:qt==1?VA_CHEST_ONE:VA_CHEST_PUT,qt?state.bag[selected].id:NULL,selected,cs);
   selected=-1;return;
  }
  if(pane==VS_KILN){if(state.storage[cs].count)action(VA_KILN_TAKE,NULL,cs,0);return;}
  if(storage_selected==cs){storage_selected=-1;return;}
  if(storage_selected>=0){action(qt==2?VA_CHEST_MOVE_HALF:qt==1?VA_CHEST_MOVE_ONE:VA_CHEST_MOVE,qt?state.storage[storage_selected].id:NULL,storage_selected,cs);storage_selected=-1;return;}
  if(state.storage[cs].count)storage_selected=cs;
  return;
 }
 if(at<0)return;
 if(storage_selected>=0){action(qt==2?VA_TAKE_HALF:qt==1?VA_TAKE_ONE:VA_CHEST_TAKE,qt?state.storage[storage_selected].id:NULL,storage_selected,at);storage_selected=-1;return;}
 if(selected==at){selected=-1;return;}
 if(selected>=0){action(qt==2?VA_SWAP_HALF:qt==1?VA_SWAP_ONE:VA_SWAP,qt?state.bag[selected].id:NULL,selected,at);selected=-1;return;}
 if(state.bag[at].count)selected=at;
}
static int book_count_item(const char *id,int any_log){
 int n=0;for(int i=0;i<VF_SLOTS;i++)if(state.bag[i].count>0&&
  (any_log?item_is_log(state.bag[i].id):!strcmp(id,state.bag[i].id)))n+=state.bag[i].count;
 return n;
}
static int book_can_craft(const VFRecipe *r){
 if(r->workbench&&!station)return 0;
 if(!strcmp(r->id,"planks"))return book_count_item("log",1)>0;
 for(int i=0;i<r->ingredients;i++)if(book_count_item(r->cost[i].id,0)<r->cost[i].count)return 0;
 return 1;
}
static int book_visible(int *indices){
 int n=0;
 for(int i=0;i<recipe_count;i++){
  VFRecipe *r=&recipe[i];
  if(r->workbench&&!station)continue;
  int tool=strstr(r->id,"_pick")||strstr(r->id,"_axe")||!strcmp(r->id,"survey_compass")||!strcmp(r->id,"fishing_rod");
  int sword=strstr(r->id,"_sword")!=NULL;
  if((book_group==1&&!tool)||(book_group==2&&!sword)||(book_group==3&&(tool||sword)))continue;
  if(book_afford&&!book_can_craft(r))continue;
  indices[n++]=i;
 }
 return n;
}
static void book_click(int x,int y){
 int indices[VF_RECIPES];int n=book_visible(indices);
 if(y>=90&&y<115){
  if(x>=201&&x<355){book_group=(book_group+1)%4;book_page=0;book_selected=-1;}
  else if(x>=360&&x<530){book_afford=!book_afford;book_page=0;book_selected=-1;}
  return;
 }
 if(x>=201&&x<486&&y>=120&&y<252){
  int i=book_page*4+(y-120)/33;
  if(i<n){book_selected=indices[i];
   if(!station&&book_can_craft(&recipe[book_selected]))action(VA_CRAFT,recipe[book_selected].id,0,0);
  }
  return;
 }
 if(y>=255&&y<281&&x>=201&&x<486){
  if(x<310&&book_page>0)book_page--;
  else if(x>=370&&(book_page+1)*4<n)book_page++;
  return;
 }
 if(x>=509&&x<748&&y>=245&&y<278&&book_selected>=0&&book_selected<recipe_count&&book_can_craft(&recipe[book_selected]))
  action(VA_CRAFT,recipe[book_selected].id,0,0);
}
static void craft_click(int x,int y,int btn){
 if(zone==4&&x>=800&&x<=946&&y>=20&&y<=62){if(btn==SDL_BUTTON_LEFT)action(VA_PVP,NULL,!state.pvp,0);return;}
 if(pane!=VS_TRADE&&x>=590&&x<=748&&y>=289&&y<314){transfer_amount=(transfer_amount+1)%3;return;}
 if(pane==VS_TRADE){
  if(state.quest.available&&x>=520&&x<668&&y>=40&&y<69){quest_tab=!quest_tab;return;}
  if(quest_tab&&state.quest.available){
   VFQuest q=state.quest;VFQuestDef d=vf_quest_def(q.active);
   if(y>=294&&y<331&&x>=218&&x<429){
    if(q.active&&q.return_here&&q.progress>=d.goal&&!q.claimed)action(VA_QUEST_DELIVER,NULL,0,0);
    else if(!q.active&&q.offer&&!q.claimed&&q.completed<99999)action(VA_QUEST_ACCEPT,NULL,0,0);
   }else if(q.active&&y>=294&&y<331&&x>=447&&x<658)action(VA_QUEST_CANCEL,NULL,0,0);
   return;
  }
  if(x>=207&&x<=748&&y>=109&&y<=476){
   int choice=(y-109)/34;
   if(choice<state.offer_count&&(y-109)%34<30)action(VA_TRADE,state.offers[choice].id,0,0);
  }
  return;
 }
 if(pane==VS_CHEST||pane==VS_KILN){storage_click(x,y,btn);return;}
 if(y>=50&&y<80&&x>=545&&x<680){recipe_book=!recipe_book;clear_grid();return;}
 if(recipe_book&&y<289){if(btn==SDL_BUTTON_LEFT)book_click(x,y);return;}
 if(!recipe_book&&x>=509&&x<=727&&y>=195&&y<220){int n=0;result(&n);if(n>1){cycle++;return;}}
 int w=grid_width(),gx=(x-CRAFTX)/CX,gy=(y-CRAFTY)/CX;
 if(!recipe_book&&x>=CRAFTX&&y>=CRAFTY&&gx<w&&gy<w&&(x-CRAFTX)%CX<49&&(y-CRAFTY)%CX<49){
  int i=gy*3+gx,prev=grid[i];
  grid[i]=(btn==SDL_BUTTON_RIGHT||selected<0||prev==selected)?-1:selected;
  if(!valid_grid()){grid[i]=prev;notify("В этой стопке больше нет предметов");}
  cycle=0;return;
 }
 if(!recipe_book&&x>=RESULTX&&x<RESULTX+77&&y>=RESULTY&&y<RESULTY+54){
  if(btn==SDL_BUTTON_RIGHT){cycle++;return;}
  int v=result(NULL);if(v<0)return;
  char msg[VF_TEXT]={0};
  if(mode_action(1,recipe[v].id,0,0,msg)){
   char ok[128];snprintf(ok,sizeof(ok),zone==4?"Отправлено: %s x%d":"Сделано: %s x%d",friendly(recipe[v].id),recipe[v].count);
   notify(ok);clear_grid();selected=-1;
  }else notify(msg);
  mode_state(&state);return;
 }
 if(x<BAGX||x>=BAGX+BX*9||y<BAGY||y>=BAGY+4*BY)return;
 int r=(y-BAGY)/BY,c=(x-BAGX)/BX;
 int v=r==3?c:(r+1)*9+c;
 if(v==selected){selected=-1;return;}
 if(selected<0){if(state.bag[v].count)selected=v;return;}
 int qt=transfer_choice(btn);
 action(qt==2?VA_SWAP_HALF:qt==1?VA_SWAP_ONE:VA_SWAP,qt?state.bag[selected].id:NULL,selected,v);selected=-1;clear_grid();
}


/* Desktop drag uses exactly the same authoritative inventory actions as
   click-to-move. A stale source snapshot cancels instead of moving a new item. */
static int drag_cell(int x,int y,int *kind){
 if(pane==VS_TRADE)return -1;
 int at=backpack_index(x,y);if(at>=0){*kind=0;return at;}
 int cs=-1;
 if(pane==VS_CHEST)cs=click_slot(x,y,70,state.storage_count==54?6:3);
 else if(pane==VS_KILN&&y>=136&&y<200&&x>=252&&x<711){int off=x-252;if(off%170<60)cs=off/170;}
 if(cs>=0&&cs<state.storage_count){*kind=1;return cs;}
 return -1;
}
static VFStack *drag_stack(int kind,int index){
 if(index<0)return NULL;
 if(!kind)return index<VF_SLOTS?state.bag+index:NULL;
 return index<state.storage_count?state.storage+index:NULL;
}
static void inventory_mouse_down(int x,int y,int button){
 if(button!=SDL_BUTTON_LEFT){craft_click(x,y,button);return;}
 int kind=0,index=drag_cell(x,y,&kind);
 VFStack *from=drag_stack(kind,index);
 if(!from||!from->count){craft_click(x,y,button);return;}
 inv_drag=(VFDrag){.active=1,.kind=kind,.slot=index,.x=x,.y=y,.sx=x,.sy=y,.pane=pane,.amount=transfer_choice(button),.item=*from};
}
static void inventory_mouse_motion(int x,int y){
 if(!inv_drag.active)return;
 inv_drag.x=x;inv_drag.y=y;
 if(abs(x-inv_drag.sx)+abs(y-inv_drag.sy)>7)inv_drag.moved=1;
}
static void inventory_mouse_up(int x,int y){
 if(!inv_drag.active)return;
 inventory_mouse_motion(x,y);VFDrag d=inv_drag;inv_drag=(VFDrag){0};
 if(d.pane!=pane)return;
 if(!d.moved){craft_click(d.sx,d.sy,SDL_BUTTON_LEFT);return;}
 int to_kind=0,to=drag_cell(x,y,&to_kind);if(to<0||(to_kind==d.kind&&to==d.slot))return;
 VFStack *source=drag_stack(d.kind,d.slot);
 if(!source||source->count!=d.item.count||source->durability!=d.item.durability||strcmp(source->id,d.item.id)){
  notify("Стопка изменилась");return;
 }
 int op=-1,from=d.slot,target=to,qt=d.amount;
 if(!d.kind&&!to_kind)op=qt==2?VA_SWAP_HALF:qt==1?VA_SWAP_ONE:VA_SWAP;
 else if(!d.kind&&to_kind){
  if(pane==VS_CHEST)op=qt==2?VA_CHEST_HALF:qt==1?VA_CHEST_ONE:VA_CHEST_PUT;
  else if(pane==VS_KILN&&to<2){op=VA_KILN_PUT;qt=0;}
 }else if(d.kind&&!to_kind){
  if(pane==VS_CHEST)op=qt==2?VA_TAKE_HALF:qt==1?VA_TAKE_ONE:VA_CHEST_TAKE;
  else if(pane==VS_KILN){op=VA_KILN_TAKE;qt=0;target=0;}
 }else if(pane==VS_CHEST)op=qt==2?VA_CHEST_MOVE_HALF:qt==1?VA_CHEST_MOVE_ONE:VA_CHEST_MOVE;
 if(op<0)return;
 action(op,qt?d.item.id:NULL,from,target);
 selected=storage_selected=-1;clear_grid();
}

static void book_pattern(const VFRecipe *r,VFStack *out){
 const char *material=r->ingredients?r->cost[0].id:"";
 for(int j=0;j<r->ingredients;j++)if(strcmp(r->cost[j].id,"stick")){material=r->cost[j].id;break;}
 if(!strcmp(r->id,"planks")){for(int j=0;j<VF_SLOTS;j++)if(state.bag[j].count&&item_is_log(state.bag[j].id)){material=state.bag[j].id;break;}}
 const char *pattern=NULL;
 const char *id=r->id;
 if(strstr(id,"_pick"))pattern="MMM.S..S.";
 else if(strstr(id,"_axe"))pattern="MM.MS..S.";
 else if(strstr(id,"_sword"))pattern=".M..M..S.";
 else if(!strcmp(id,"planks")||strstr(id,"_planks"))pattern="M........";
 else if(strstr(id,"_slab"))pattern="...MMM...";
 else if(strstr(id,"_stairs"))pattern="M..MM.MMM";
 else if(!strcmp(id,"stick"))pattern="M..M.....";
 else if(!strcmp(id,"workbench"))pattern="MM.MM....";
 else if(!strcmp(id,"torch"))pattern=".M..S....";
 else if(!strcmp(id,"expedition_lantern"))pattern="...CGC.T.";
 else if(!strcmp(id,"survey_compass"))pattern="...MGM...";
 else if(!strcmp(id,"fishing_rod"))pattern="..S.SMS..";
 else if(!strcmp(id,"bread"))pattern="...MMM...";
 else if(!strcmp(id,"bucket"))pattern="M.M.M....";
 else if(!strcmp(id,"door"))pattern="MM.MM.MM.";
 else if(!strcmp(id,"bandage")||!strcmp(id,"canvas"))pattern="MM.......";
 else if(!strcmp(id,"chest")||!strcmp(id,"furnace"))pattern="MMMM.MMMM";
 memset(out,0,9*sizeof(*out));
 if(pattern){
  for(int i=0;i<9;i++){
   char ch=pattern[i];if(ch=='.')continue;
   const char *ingredient=ch=='S'?"stick":ch=='C'?"copper_ingot":ch=='G'?"glass":ch=='T'?"torch":material;
   snprintf(out[i].id,sizeof(out[i].id),"%s",ingredient);out[i].count=1;
  }
 }else{
  /* Unknown special recipe: show its true ingredients, not an invented grid. */
  int a=0;for(int j=0;j<r->ingredients&&a<9;j++)for(int k=0;k<r->cost[j].count&&a<9;k++){
   snprintf(out[a].id,sizeof(out[a].id),"%s",r->cost[j].id);out[a++].count=1;
  }
 }
}
static void bag_caption(int x,int y,uint32_t color){
 int used=0;for(int i=9;i<VF_SLOTS;i++)if(state.bag[i].count)used++;
 char line[96];snprintf(line,sizeof(line),"РЮКЗАК %d/27  HP %.0f  ЕДА %.0f  СМЕРТИ %d",used,state.hp,state.food,state.deaths);
 label(x,y,line,color,1,47);
}
static void book_draw(uint32_t paper,uint32_t muted,uint32_t tan){
 int indices[VF_RECIPES];int n=book_visible(indices);
 int pages=(n+3)/4;if(pages<1)pages=1;if(book_page>=pages)book_page=pages-1;
 if(book_selected>=0){int found=0;for(int i=0;i<n;i++)if(indices[i]==book_selected)found=1;if(!found)book_selected=-1;}
 if(book_selected<0&&station&&n)book_selected=indices[0];
 const char *const groups[]={"Все рецепты","Инструменты","Оружие","Основа"};
 rect(201,90,154,25,0xff344341);label(209,94,groups[book_group],paper,1,18);
 rect(360,90,170,25,0xff344341);label(367,94,book_afford?"Доступные":"Все ресурсы",paper,1,20);
 for(int i=0;i<4&&book_page*4+i<n;i++){
  int q=indices[book_page*4+i],y=120+i*33;VFRecipe *r=&recipe[q];
  VFStack item={0};snprintf(item.id,sizeof(item.id),"%s",r->id);item.count=r->count;
  rect(201,y,285,31,q==book_selected?0xff52684c:0xff30443a);
  box(203,y+1,32,28,&item,0);
  label(241,y+7,friendly(r->id),book_can_craft(r)?paper:muted,1,29);
 }
 if(!n)label(203,132,"Нет доступных рецептов",muted,1,32);
 char page[32];snprintf(page,sizeof(page),"%d / %d",book_page+1,pages);
 rect(201,255,100,25,0xff344341);label(211,259,"<",paper,1,5);
 label(316,259,page,muted,1,12);
 rect(386,255,100,25,0xff344341);label(399,259,">",paper,1,5);
 rect(509,120,239,160,0xff263a2d);
 if(book_selected<0){label(520,130,"Выбери рецепт",muted,1,26);return;}
 VFRecipe *r=&recipe[book_selected];
 label(520,126,friendly(r->id),paper,1,27);
 if(station){
  VFStack preview[9],result={0};book_pattern(r,preview);
  for(int i=0;i<9;i++)box(519+(i%3)*27,145+(i/3)*27,25,25,&preview[i],0);
  label(609,175,">",tan,2,2);snprintf(result.id,sizeof(result.id),"%s",r->id);result.count=r->count;
  box(647,156,60,54,&result,book_can_craft(r));label(520,228,book_can_craft(r)?"Ресурсы готовы":"Не хватает ресурсов",muted,1,27);
 }else if(!strcmp(r->id,"planks"))label(520,145,"Любое бревно ×1",muted,1,26);
 else for(int i=0;i<r->ingredients&&i<5;i++){
  char cost[96];snprintf(cost,sizeof(cost),"%s x%d",friendly(r->cost[i].id),r->cost[i].count);
  label(520,145+i*18,cost,book_count_item(r->cost[i].id,0)>=r->cost[i].count?paper:muted,1,27);
 }
 rect(509,245,239,33,book_can_craft(r)?0xff52684c:0xff344341);
 label(520,253,book_can_craft(r)?"Создать":"Не хватает ресурсов",book_can_craft(r)?tan:muted,1,26);
}
static void storage_draw(uint32_t paper,uint32_t muted,uint32_t tan){
 rect(0,0,WW,WH,0xa8101d19);rect(159,24,642,488,0xff141e20);rect(159,24,642,2,0xffd6a36b);
 if(pane==VS_CHEST){
  label(201,37,state.storage_count==54?"ДВОЙНОЙ СУНДУК":"СУНДУК",paper,2,33);
  int n=state.storage_count;
  for(int i=0;i<n;i++)box(BAGX+(i%9)*BX,70+(i/9)*BY,54,34,&state.storage[i],storage_selected==i);
  if(n==54)rect(198,185,542,1,0xffac956e);
 }else{
  label(201,47,"ПЕЧЬ",paper,2,33);
  label(248,113,"СЫРЬЁ",paper,1,10);label(414,113,"ТОПЛИВО",paper,1,13);label(587,113,"РЕЗУЛЬТАТ",paper,1,13);
  for(int i=0;i<3;i++)box(252+i*170,136,60,60,&state.storage[i],0);
  rect(252,218,400,8,0xff343c3e);
  rect(252,218,(int)(400*clip((float)state.kiln_progress/8,0,1)),8,tan);
  char txt[90];snprintf(txt,sizeof(txt),state.kiln_burn>0?"Готовка %.0f%%  ·  Огонь %.0f с":"Ожидает сырьё и топливо (%.0f%%)",100*clip((float)(state.kiln_progress/8),0,1),state.kiln_burn);label(252,237,txt,muted,1,48);
  label(201,275,"Положи сырьё и топливо. Нажми на результат, чтобы забрать.",muted,1,73);
 }
 bag_caption(201,299,paper);
 rect(590,289,158,25,0xff344341);
 label(599,294,transfer_amount==1?"Перенос: 1":transfer_amount==2?"Половина":"Вся стопка",paper,1,25);
 for(int r=0;r<4;r++)for(int c=0;c<9;c++){int i=r==3?c:(r+1)*9+c;
  box(BAGX+c*BX,BAGY+r*BY,54,34,&state.bag[i],i==selected);
 }
#ifdef __ANDROID__
 rect(699,34,86,30,0xff3a4d49);label(704,41,"ЗАКРЫТЬ",paper,1,10);
#endif
 label(201,476,pane==VS_CHEST?"Выбери стопку и ячейку. ПКМ: 1 шт; Shift: половина.":"Выбери предмет в рюкзаке, затем ячейку печи.",muted,1,72);
}
static const char *profession_label(int type){
 switch(type){case 8:return "ФЕРМЕР";case 9:return "КУЗНЕЦ";case 10:return "РЫБАК";case 11:return "ПЛОТНИК";case 12:return "КАМЕНЩИК";default:return "ТОРГОВЕЦ";}
}
static void trade_draw(uint32_t paper,uint32_t muted,uint32_t tan){
 rect(0,0,WW,WH,0x79090c0c);
 rect(180,23,600,488,0xff172526);rect(180,23,600,2,0xffe1ab74);
 label(209,43,profession_label(state.profession),paper,2,29);
 if(state.quest.available){
  rect(520,40,148,29,quest_tab?0xffd7b76c:0xff40544c);
  label(528,46,quest_tab?"СДЕЛКИ":"КВЕСТЫ",quest_tab?0xff182a1f:paper,1,17);
 }
#ifdef __ANDROID__
 rect(679,40,85,28,0xff40544c);label(691,46,"ЗАКРЫТЬ",paper,1,11);
#endif
 if(quest_tab&&state.quest.available){
  VFQuest q=state.quest;
  VFQuestDef d=vf_quest_def(q.active?q.active:q.offer);
  char t[192];
  const char *rank=q.completed>=10?"Друг деревни":q.completed>=3?"Надёжный помощник":q.completed?"Помощник":"Новичок";
  snprintf(t,sizeof(t),"Репутация: %s (%d)  /  День %d",rank,q.completed,q.day);
  label(210,88,t,muted,1,66);
  rect(207,121,541,155,0xff263a32);
  if(d.goal){
   label(220,133,q.active?"ВЗЯТОЕ ПОРУЧЕНИЕ":"ПОСТАВКА ДЛЯ ДЕРЕВНИ",tan,2,31);
   snprintf(t,sizeof(t),"Принести: %d x %s",d.goal,friendly(d.cost));label(220,174,t,paper,1,66);
   snprintf(t,sizeof(t),"Награда: %d x изумруд + репутация",d.reward);label(220,198,t,paper,1,66);
   if(q.active){
    snprintf(t,sizeof(t),"В рюкзаке: %d / %d  /  X %d Z %d",q.progress,d.goal,q.x,q.z);
    label(220,222,t,paper,1,66);
    rect(220,249,500,6,0xff526156);rect(220,249,500*q.progress/d.goal,6,tan);
   }else label(220,229,"Прими заказ, собери материалы и вернись к жителю.",muted,1,66);
  }else label(220,145,"Сейчас нет доступного задания.",paper,1,66);
  int enable=q.active?(q.return_here&&q.progress>=d.goal&&!q.claimed):q.offer&&!q.claimed&&q.completed<99999;
  rect(218,294,211,37,enable?0xffd7b76c:0xff35443d);
  label(230,304,q.active?"СДАТЬ ЗАКАЗ":"ВЗЯТЬ ЗАКАЗ",enable?0xff182a1f:muted,1,24);
  if(q.active){rect(447,294,211,37,0xff40544c);label(459,304,"ОТМЕНИТЬ",paper,1,24);}
  label(218,344,q.claimed?"Сегодня награда уже получена":q.active&&!q.return_here?"Вернись к выдавшему поручение жителю":"Одно выполненное поручение в игровой день.",muted,1,66);
  label(218,373,"Отмена не забирает материалы из рюкзака.",muted,1,66);
  return;
 }
 label(210,87,"ПРИНЕСТИ                      ПОЛУЧИТЬ",muted,1,65);
 int n=state.offer_count<11?state.offer_count:11;
 for(int i=0;i<n;i++){
  const VFOffer *o=state.offers+i;int n2=0;
  for(int j=0;j<VF_SLOTS;j++)if(!strcmp(o->in.id,state.bag[j].id))n2+=state.bag[j].count;
  int y=109+i*34;
  rect(207,y,541,30,n2>=o->in.count?0xff35524c:0xff253539);
  char s[128];snprintf(s,sizeof(s),"%d x %s",o->in.count,friendly(o->in.id));label(218,y+6,s,paper,1,30);
  label(465,y+6,">",tan,1,1);
  snprintf(s,sizeof(s),"%d x %s",o->out.count,friendly(o->out.id));label(490,y+6,s,paper,1,31);
 }
 if(!n)label(218,132,"Жду предложения торговца",muted,1,66);
 label(210,483,"Нажми на сделку, чтобы обменять. Esc / E — закрыть.",muted,1,67);
}
static const char *native_biome_name(int v){
 static const char *const names[]={"Старый мир","Луг","Лес","Пустыня","Саванна акаций","Березняк","Вишнёвая роща","Снежный лес","Побережье"};
 return v>=0&&v<9?names[v]:names[0];
}
enum { JOURNAL_ROWS=5 };
static int journal_page;
static void journal_toggle(int opened){
 show_journal=opened;
 if(opened){journal_page=0;last_w_key=0;run_key=0;}
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(!opened&&focused&&!iso_enabled?SDL_TRUE:SDL_FALSE);
#endif
}
static int journal_can_route(void){
 for(int i=0;i<VF_SLOTS;i++)if(state.bag[i].count&&!strcmp(state.bag[i].id,"survey_compass"))return 1;
 return 0;
}
static int journal_pages(void){
 int pages=(state.route_history+JOURNAL_ROWS-1)/JOURNAL_ROWS;
 return pages>0?pages:1;
}
static void journal_shift(int delta){
 journal_page=SDL_max(0,SDL_min(journal_pages()-1,journal_page+delta));
}
static int journal_is_selected(VFJournalMark v){
 return v.kind==state.route_kind&&v.x==state.route_x&&v.y==state.route_y&&v.z==state.route_z;
}
static const char *journal_mark_name(int kind){
 return kind==2?"Заброшенная обсерватория":kind==3?"Покинутый лагерь":"Деревня";
}
static void journal_select(int visible){
 int i=state.route_history-1-journal_page*JOURNAL_ROWS-visible;
 if(i<0||i>=state.route_history||visible<0||visible>=JOURNAL_ROWS)return;
 if(!journal_can_route()){notify("Нужен полевой компас в рюкзаке");return;}
 VFJournalMark m=state.journal[i];
 if(!m.kind||journal_is_selected(m))return;
 char id[48];snprintf(id,sizeof(id),"%s:%d:%d:%d",vf_journal_kind(m.kind),m.x,m.y,m.z);
 action(VA_ROUTE_RETURN,id,0,0);
}
static void journal_click(int x,int y){
 if(x>=742&&x<802&&y>=54&&y<90){journal_toggle(0);return;}
 if(x>=171&&x<794&&y>=162&&y<162+JOURNAL_ROWS*47){journal_select((y-162)/47);return;}
 if(y>=407&&y<448){if(x>=168&&x<271)journal_shift(-1);else if(x>=685&&x<794)journal_shift(1);}
}
static void journal(uint32_t paper,uint32_t muted,uint32_t tan){
 journal_shift(0);
 rect(0,0,WW,WH,0x81091619);rect(151,51,658,407,0xff1a2b2c);rect(151,51,658,2,tan);
 label(169,65,"ДНЕВНИК ЭКСПЕДИЦИИ",paper,2,31);
 rect(742,55,57,34,0xff304840);label(757,63,"X",paper,1,2);
 char l[124];
 if(zone==1){snprintf(l,sizeof(l),"Сид: %u   /   %s",state.seed,native_biome_name(state.biome));label(169,102,l,muted,1,63);}
 else label(169,102,"Ориентиры общего мира",muted,1,55);
 if((state.depth_progress&1u)||state.dimension){
  const char *phase=state.depth_progress&16u?"Горн покорён":state.depth_progress&8u?"Забери награду":
   state.depth_progress&4u?"Страж горна ждёт":state.depth_progress&2u?"Крепость найдена":"Найди крепость";
  snprintf(l,sizeof(l),"Тлеющие глубины: %s",phase);label(169,129,l,tan,1,70);
 }
 int enabled=journal_can_route();
 if(!state.route_history)label(169,180,"Компас помогает находить ориентиры.",muted,1,70);
 for(int row=0;row<JOURNAL_ROWS;row++){
  int i=state.route_history-1-journal_page*JOURNAL_ROWS-row;if(i<0)break;
  VFJournalMark m=state.journal[i];int y=162+row*47,selected_mark=journal_is_selected(m);
  rect(171,y,622,41,selected_mark?0xff304840:0xff223335);
  label(181,y+4,journal_mark_name(m.kind),paper,1,42);
  snprintf(l,sizeof(l),"X %d   Y %d   Z %d",m.x,m.y,m.z);label(181,y+23,l,muted,1,48);
  label(662,y+13,selected_mark?"По пути":"Маршрут",enabled?tan:muted,1,14);
 }
 rect(171,408,98,36,0xff304840);label(182,413,"< Назад",paper,1,12);
 rect(685,408,108,36,0xff304840);label(699,413,"Вперёд >",paper,1,12);
 snprintf(l,sizeof(l),"%d / %d   ·   %d отметок",journal_page+1,journal_pages(),state.route_history);
 label(308,409,l,paper,1,45);
 if(!enabled)label(308,427,"Нужен полевой компас",muted,1,33);
}
static void local_chat(const char *name,const char *text){
 if(solo_chat_count==VF_CHAT_HISTORY){memmove(solo_chat,solo_chat+1,(VF_CHAT_HISTORY-1)*sizeof(*solo_chat));solo_chat_count--;}
 VFChat *l=solo_chat+solo_chat_count++;snprintf(l->who,sizeof(l->who),"%s",name);snprintf(l->text,sizeof(l->text),"%s",text);
}
static int visible_chat(VFChat *out,int limit,int skip){
#ifndef VF_VITA
 if(zone==4)return vn_chat_history(out,limit,skip);
#endif
 int end=solo_chat_count-skip;if(end<0)end=0;
 int n=end<limit?end:limit;
 if(n)memcpy(out,solo_chat+end-n,(size_t)n*sizeof(*out));
 return n;
}
static const char *chat_tail(const char *text,int count){
 const char *p=text;int n=0;
 for(const unsigned char *q=(const unsigned char *)p;*q;q++)if((*q&0xc0)!=0x80)n++;
 while(n>count&&*p){p++;while(((unsigned char)*p&0xc0)==0x80)p++;n--;}
 return p;
}
static void chat_panel(uint32_t paper){
 if(!chat_open){
  if(zone==4&&state.chat_seq!=chat_seen_seq){chat_seen_seq=state.chat_seq;chat_preview_until=SDL_GetTicks64()+9000;}
  if(zone==4&&state.chat_count&&SDL_GetTicks64()<chat_preview_until&&!inv&&!show_journal){
   int n=state.chat_count>2?2:state.chat_count;
   rect(17,332,530,n*22+10,0xca1a2729);
   for(int i=0;i<n;i++){const VFChat *l=state.chat+state.chat_count-n+i;char line[VF_CHAT_TEXT+80];
    snprintf(line,sizeof(line),"%.47s: %.*s",l->who,VF_CHAT_TEXT-1,l->text);label(26,338+i*22,line,paper,1,63);}
  }return;
 }
 rect(16,104,928,338,0xee1a2729);
 label(33,115,zone==4?"ЧАТ КОМНАТЫ / КОМАНДЫ":"ЧАТ / КОНСОЛЬ ОДИНОЧНОГО МИРА",paper,1,86);
 rect(715,111,62,25,0xff344341);label(726,117,"<",paper,1,5);
 rect(783,111,62,25,0xff344341);label(794,117,">",paper,1,5);
 rect(852,111,76,25,0xff344341);label(858,117,"ЗАКР.",paper,1,8);
 VFChat lines[8];int n=visible_chat(lines,8,chat_skip);
 if(!n)label(33,153,zone==1?"Команды: /help, /seed, /locate village":"Команды комнаты: /seed, /depths return",paper,1,92);
 char rows[32][420];int row_count=0;
 for(int i=0;i<n;i++){
  char line[VF_CHAT_TEXT+80];snprintf(line,sizeof(line),"%.47s: %.*s",lines[i].who,VF_CHAT_TEXT-1,lines[i].text);
  const char *p=line;while(*p&&row_count<32){
   const char *q=p;int chars=0;
   while(*q&&chars<96){q++;while(((unsigned char)*q&0xc0)==0x80)q++;chars++;}
   size_t len=(size_t)(q-p);if(len>=sizeof(rows[0]))len=sizeof(rows[0])-1;
   memcpy(rows[row_count],p,len);rows[row_count++][len]=0;p=q;
  }
 }
 for(int i=row_count>8?row_count-8:0,y=151;i<row_count;i++,y+=22)label(33,y,rows[i],paper,1,96);
 if(chat_result[0]){rect(28,333,902,35,0xff304840);label(36,342,chat_result,0xffe7bc65,1,107);}
 rect(28,375,766,45,0xff111c20);label(37,389,chat_tail(chat_edit,92),paper,1,94);
 rect(802,375,128,45,0xff436758);label(813,389,"ОТПРАВИТЬ",paper,1,15);
 label(34,423,"Enter: отправить   Esc: закрыть   PgUp/PgDn: история",0xffb9d3c5,1,95);
}
static void chat_toggle(int on){
 chat_open=on;chat_prefill_slash=0;
 if(on){chat_skip=0;chat_edit[0]=chat_result[0]=0;SDL_SetRelativeMouseMode(SDL_FALSE);SDL_StartTextInput();}
 else{chat_edit[0]=0;SDL_StopTextInput();SDL_SetRelativeMouseMode(iso_enabled?SDL_FALSE:SDL_TRUE);}
#ifdef __ANDROID__
 moving=looking=hitting=jumping_touch=0;move_x=move_y=0;
#endif
}
static void chat_input(const char *s){
 if(chat_prefill_slash){chat_prefill_slash=0;if(!strcmp(s,"/")&&!strcmp(chat_edit,"/"))return;}
 size_t use=strlen(chat_edit),n=strlen(s);
 int count=vf_chat_char_count(chat_edit,use);if(count<0)return;
 for(size_t j=0;j<n&&count<256;){
  uint32_t v;size_t w=vf_utf8_step((const unsigned char *)s+j,n-j,&v);
  if(!w||v<32||(v>=127&&v<=159)||use+w>=sizeof(chat_edit))break;
  memcpy(chat_edit+use,s+j,w);use+=w;j+=w;count++;
 }
 chat_edit[use]=0;
}
static void chat_send(void){
 if(!*chat_edit)return;
 char msg[VF_TEXT]={0};
 if(zone==1){
  if(chat_edit[0]=='/'){
   vf_command(chat_edit,msg);snprintf(chat_result,sizeof(chat_result),"%s",msg);
   local_chat("Консоль",msg);vf_state(&state);
  }else local_chat("Ты",chat_edit);
  chat_edit[0]=0;chat_skip=0;return;
 }
#ifndef VF_VITA
 if(vn_chat(chat_edit,msg)){chat_edit[0]=0;chat_skip=0;snprintf(chat_result,sizeof(chat_result),"Ожидаю ответ ведущего");}
 else snprintf(chat_result,sizeof(chat_result),"%s",msg);
#endif
}
static void chat_scroll(int dir){
 if(dir>0){VFChat line;if(chat_skip+1<VF_CHAT_HISTORY&&visible_chat(&line,1,chat_skip+1)>0)chat_skip++;}
 else if(chat_skip>0)chat_skip--;
}
static void chat_click(int x,int y){
 if(y>=111&&y<=136){
  if(x>=715&&x<=777)chat_scroll(1);
  else if(x>=783&&x<=845)chat_scroll(-1);
  else if(x>=852&&x<=928)chat_toggle(0);
 }else if(y>=375&&y<=420){if(x>=802&&x<=930)chat_send();else if(x>=28&&x<794)SDL_StartTextInput();}
}
static void chat_key(SDL_Keycode k){
 if(k==SDLK_ESCAPE||k==SDLK_AC_BACK){chat_toggle(0);return;}
 if(k==SDLK_RETURN||k==SDLK_KP_ENTER){chat_send();return;}
 if(k==SDLK_PAGEUP){chat_scroll(1);return;}
 if(k==SDLK_PAGEDOWN){chat_scroll(-1);return;}
 if(k==SDLK_BACKSPACE){size_t n=strlen(chat_edit);if(n){--n;while(n&&((unsigned char)chat_edit[n]&0xc0)==0x80)--n;chat_edit[n]=0;}}
 if(k==SDLK_v&&(SDL_GetModState()&(KMOD_CTRL|KMOD_GUI))){
  char *p=SDL_GetClipboardText();if(p){chat_input(p);SDL_free(p);}
 }
}
static int hud_details;
typedef struct {uint32_t paper,muted,panel,accent,edge;} HudTheme;
static HudTheme hud_theme(void){
 return state.dimension
   ?(HudTheme){0xfff5f8ee,0xffe3c5bf,0xed261921,0xffffbd8b,0x3dffd1bb}
   :(HudTheme){0xfff5f8ee,0xffc6d4c9,0xe00f1b1a,0xffa8e0c7,0x3bf2fff2};
}
static int hud_width(const char *s){
 return hud_measure(s,HF_BODY);
}
static void hud_card(int x,int y,int w,int h,uint32_t c){
 /* Four clipped corner pixels, like Field HUD's small CSS radius. */
 rect(x+2,y,w-4,h,c);rect(x,y+2,2,h-4,c);rect(x+w-2,y+2,2,h-4,c);
}
static void hud_text_card(int x,int y,const char *s,uint32_t bg,uint32_t fg){
 hud_card(x,y,hud_width(s)+14,19,bg);
 hud_text(x+7,y+1,s,fg,HF_BODY);
}
static int hud_condition(char *out,size_t cap){
 snprintf(out,cap,"%s%s%s%s%s",
  state.afk?"AFK: урон и голод на паузе":"",
  state.afk&&state.sheltered?"  ·  ":"",state.sheltered?"Под укрытием":"",
  (state.afk||state.sheltered)&&state.food<5?"  ·  ":"",state.food<5?"Голод":"");
 return out[0]!=0;
}
static const char *hud_objective(const char **hint){
 if(state.dimension){
  if(state.depth_progress&16u){*hint="Камень разлома вернёт на поверхность.";return "Горн покорён";}
  if(state.depth_progress&8u){*hint="Вернись к алтарю горна.";return "Забери награду";}
  if(state.depth_progress&4u){*hint="Отойди от красных меток перед ударом.";return "Победи Стража горна";}
  if(!(state.depth_progress&32u)&&!(state.depth_progress&2u)){*hint="Исследуй Тлеющие глубины.";return "Найди крепость";}
  *hint="Собери жаровое ядро, осколок и печать.";return "Найди алтарь горна";
 }
 if(state.world_gen!=2&&zone!=4){*hint="";return NULL;}
 static const char *const titles[]={"Добудь древесину","Собери верстак","Сделай первую кирку","Зажги факел","Освой железо"};
 static const char *const hints[]={"ЛКМ на стволе дерева","E → доски → верстак","Поставь верстак и открой ПКМ","Уголь и палка; либо обожги бревно в печи","Каменная кирка → руда → печь"};
 for(int i=0;i<5;i++)if(!(state.survival_flags&(1u<<i))){*hint=hints[i];return titles[i];}
 *hint="";return NULL;
}
static int hud_interaction(char *out,size_t cap){
 const char *held=state.bag[slot].id,*target=state.target_name,*prompt=NULL;char buf[150];
 if(state.target&&!strcmp(target,"depths_gate"))prompt=state.dimension?"Вернуться на поверхность":"Войти в Нижний мир";
 else if(state.target&&!strcmp(target,"depths_altar"))prompt=(state.depth_progress&8u)?"Забрать награду":"Осмотреть алтарь";
 else if(!strcmp(held,"survey_compass")){
  if(!state.route_kind){if(state.route_history)snprintf(buf,sizeof(buf),"Искать ориентир · отмечено: %d",state.route_history);else snprintf(buf,sizeof(buf),"Искать ориентир");}
  else{
   static const char *arrows[]={"↑","↗","→","↘","↓","↙","←","↖"};
   const char *where=state.route_kind==1?"Деревня":state.route_kind==2?"Обсерватория":"Покинутый лагерь";
   double x=state.route_x+.5-state.x,z=state.route_z+.5-state.z,d=hypot(x,z),h=state.route_y+1-state.y;
   int sector=((int)lround((atan2(x,z)-hint_yaw)*4/3.141592653589793)%8+8)%8;
   if(d<=27&&fabs(h)>12)snprintf(buf,sizeof(buf),"%s · %s на %.0f бл. · сбросить",where,h>0?"выше":"ниже",fabs(h));
   else snprintf(buf,sizeof(buf),"%s · %s %.0f бл. · сбросить",where,arrows[sector],d);
  }
  prompt=buf;
 }else if(!strcmp(held,"fishing_rod")){
  prompt=!state.fishing?"Забросить удочку в воду":state.bite?"Клюёт! Подсекай!":state.fish_open?"Жди поклёвки · возможны сокровища":"Жди поклёвки · нажми, чтобы смотать";
 }else if(state.actor_target==19||(state.actor_target>=8&&state.actor_target<=12))prompt="Торговать";
 else if(state.target){
  if(!strcmp(target,"chest"))prompt="Открыть сундук";
  else if(!strcmp(target,"workbench"))prompt="Открыть верстак";
  else if(!strcmp(target,"furnace"))prompt="Открыть печь";
  else if(!strcmp(target,"door"))prompt="Открыть / закрыть дверь";
 }
 if(!prompt&&!strcmp(held,"bandage")){
  if(state.bandage_wait>0){snprintf(buf,sizeof(buf),"Бинт: %.0f с",ceil(state.bandage_wait));prompt=buf;}
  else prompt="Перевязать рану (+5)";
 }
 if(!prompt){if(cap)out[0]=0;return 0;}
#ifdef __ANDROID__
 snprintf(out,cap,"◆ · %s",prompt);
#else
 snprintf(out,cap,"ПКМ · %s",prompt);
#endif
 return 1;
}
static void hud_location(HudTheme t){
 static const char *const biomes[]={"Луг","Луг","Лес","Пустыня","Саванна акаций","Берёзовый лес","Вишнёвый сад","Зимний лес","Океан"};
 const char *biome=state.dimension?"Нижний мир":state.biome>=0&&state.biome<9?biomes[state.biome]:biomes[0];
 static const char *const sites[]={"","Деревня","Заброшенная обсерватория","Покинутый лагерь","Каменный причал","Бастион Горна","Следы старой кладки","Тлеющие глубины"};
 char place_title[180];
 if(state.landmark>0&&state.landmark<8){snprintf(place_title,sizeof(place_title),"%s · %s",biome,sites[state.landmark]);biome=place_title;}
 int x=16,y=14,w=hud_measure(biome,HF_TITLE)+38;
#ifdef __ANDROID__
 x=12;y=8;
#endif
 hud_card(x,y,w,26,t.panel);rect(x,y,2,26,t.accent);
 /* Field mark (compass cross). */
 rect(x+10,y+12,11,1,t.accent);rect(x+15,y+7,1,11,t.accent);
 rect(x+13,y+9,6,1,t.accent);rect(x+13,y+16,6,1,t.accent);
 hud_text(x+30,y+3,biome,t.paper,HF_TITLE);
 char s[140];
 int minutes=(int)fmod(floor((6+state.time/25)*60+.000001),1440);
 const char *weather=state.weather==VF_SNOW?"Снег":state.weather==VF_RAIN?"Дождь":"Ясно";
 if(state.dimension)snprintf(s,sizeof(s),"%s",hud_details?"Горнило  Под землёй":"Горнило");
 else if(hud_details)snprintf(s,sizeof(s),"День %d  %02d:%02d  %s",(int)(state.time/600)+1,minutes/60,minutes%60,weather);
 else snprintf(s,sizeof(s),"День %d  %02d:%02d",(int)(state.time/600)+1,minutes/60,minutes%60);
 int line=y+30;
 hud_card(x,line,hud_measure(s,HF_TINY)+14,19,t.panel);hud_text(x+7,line+1,s,t.muted,HF_TINY);
 line+=25;
 if(user_settings[NS_COORDS]){
  snprintf(s,sizeof(s),"X %d  Y %d  Z %d",(int)floor(state.x),(int)floor(state.y),(int)floor(state.z));
  hud_text_card(x,line,s,t.panel,t.muted);line+=25;
 }
 if(zone==4){
  snprintf(s,sizeof(s),"Онлайн: %d",state.player_count);
  hud_text_card(x,line,s,t.panel,t.muted);line+=25;
 }
 const char *hint=NULL,*goal=hud_objective(&hint);
 if(goal){
  int width=hud_measure(goal,HF_BOLD)+22;
  if(hud_details&&hint&&*hint&&hud_measure(hint,HF_BODY)+22>width)width=hud_measure(hint,HF_BODY)+22;
  hud_card(x,line,width,hud_details&&hint&&*hint?36:20,t.panel);
  hud_text(x+7,line+1,"›",t.accent,HF_TITLE);hud_text(x+14,line+1,goal,t.paper,HF_BOLD);
  if(hud_details&&hint&&*hint)hud_text(x+14,line+17,hint,t.muted,HF_BODY);
 }
}
#ifndef __ANDROID__
static void hud_vital(int x,int y,int w,double value,int food,HudTheme t){
 uint32_t c=food?0xfff7d08b:0xffffa093;
 int low=value<=(food?5:6);
 hud_card(x,y,w,21,t.panel);
 if(low)rect(x,y+1,2,19,c);
 if(food){
  for(int i=0;i<11;i++){int v=i<6?i:10-i;rect(x+12-v,y+5+i,2*v+1,1,c);}
 }else{
  rect(x+8,y+6,4,4,c);rect(x+13,y+6,4,4,c);
  for(int i=0;i<5;i++)rect(x+8+i,y+9+i,9-2*i,1,c);
 }
 for(int i=0;i<10;i++){
  int left=x+24+i*15;
  rect(left,y+9,14,4,0xff52615b);
  int fill=(int)lround(14*clip((float)((value-i*2)/2),0,1));
  if(fill)rect(left,y+9,fill,4,c);
 }
 char n[8];snprintf(n,sizeof(n),"%d",(int)ceil(clip((float)value,0,20)));
 hud_text(x+w-20,y+3,n,low?c:t.paper,HF_BOLD);
}
static int hud_tool_life(const VFStack *s){
 const char *id=s->id;
 if(!s->durability)return 0;
 if(!strcmp(id,"fishing_rod"))return 48;
 if(!strcmp(id,"depths_blade"))return 1250;
 if(!strncmp(id,"diamond_",8))return 1050;
 if(!strncmp(id,"gold_",5))return 75;
 if(!strncmp(id,"iron_",5))return 320;
 if(!strncmp(id,"copper_",7))return 165;
 if(!strncmp(id,"stone_",6))return 130;
 if(!strncmp(id,"wood_",5))return 55;
 return 0;
}
static void hud_desktop_bottom(HudTheme t){
 const int x=WW/2-210,y=WH-14-46,w=420,h=46;
 hud_card(x,y,w,h,t.edge);hud_card(x+1,y+1,w-2,h-2,0xe30e1a19);
 for(int i=0;i<9;i++){
  int left=x+3+i*46;const VFStack *s=&state.bag[i];
  if(i==slot){
   rect(left,y+1,46,h-2,0x55577469);
   rect(left,y+h-4,46,3,t.accent);
  }
  if(i!=8)rect(left+45,y+1,1,h-2,0x1ff1ffee);
  char n[12];snprintf(n,sizeof(n),"%d",i+1);
  hud_text(left+3,y+1,n,t.muted,HF_TINY);
  if(!s->count)continue;
  glyph_item(left+9,y+7,s->id);
  if(s->count>1){
   snprintf(n,sizeof(n),"%d",s->count);
   label(left+43-hud_width(n),y+29,n,t.paper,1,2);
  }
  int life=hud_tool_life(s);
  if(life){
   rect(left+5,y+h-6,36,2,0xff435458);
   rect(left+5,y+h-6,(int)lround(36*clip((float)s->durability/life,0,1)),2,0xffaeda85);
  }
 }
 hud_vital(x,y-26,206,state.hp,0,t);
 hud_vital(x+213,y-26,207,state.food,1,t);
 int now=y-48;
 if(state.oxygen<19.9){
  hud_card(WW/2-76,now,152,19,t.panel);label(WW/2-69,now+2,"Воздух",0xffb4edff,1,6);
  rect(WW/2-15,now+8,50,4,0xff435458);
  rect(WW/2-15,now+8,(int)lround(50*clip((float)state.oxygen/20,0,1)),4,0xffb4edff);
  char n[8];snprintf(n,sizeof(n),"%d",(int)ceil(clip((float)state.oxygen,0,20)));
  label(WW/2+46,now+2,n,0xffb4edff,1,2);now-=22;
 }
 if(hud_details&&state.bag[slot].count){
  const char *s=friendly(state.bag[slot].id);hud_text_card((WW-hud_width(s)-14)/2,now,s,t.panel,t.paper);
 }
 char condition[120];
 if(hud_condition(condition,sizeof(condition))){
  int w2=hud_width(condition)+14;
  hud_text_card((WW-w2)/2,now-22,condition,t.panel,t.paper);
 }
}
static void hud_cross(void){
 rect(478,267,4,6,0xc9142322);rect(477,268,6,4,0xc9142322);
 rect(479,268,2,4,0xfffbfff9);rect(478,269,4,2,0xfffbfff9);
}
#endif

#include "settings-panel.inc"
#include "field-board.inc"
static void combat_hud(double now){
 double hit=(combat_feedback.hit_until-now)/.65,strike=(combat_feedback.strike_until-now)/.65;
 char line[72];
 if(hit>0){
  unsigned a=(unsigned)(fmin(1,hit)*104);
  uint32_t shade=a<<24|0xa91e25u;
  rect(0,0,WW,11,shade);rect(0,WH-11,WW,11,shade);
  rect(0,0,11,WH,shade);rect(WW-11,0,11,WH,shade);
  snprintf(line,sizeof(line),"-%.3g HP",combat_feedback.hit_damage);
  rect(WW/2-57,WH/2+34,112,22,0xc7492226);label(WW/2-50,WH/2+37,line,0xffffc3b8,1,16);
 }
 if(strike>0){
  snprintf(line,sizeof(line),"%s-%.3g",combat_feedback.critical?"КРИТ! ":"",combat_feedback.strike_damage);
  int y=WH/2-36-(int)((1-strike)*18);
  rect(WW/2-56,y,112,21,0xc71d2828);label(WW/2-49,y+2,line,combat_feedback.critical?0xffffd060:0xffeafde8,1,16);
 }
}
static void clear_backbuffer(void){
 /* The SDL backbuffer is undefined after Present. Clear the entire target,
    including the letterbox outside the logical viewport, on every frame. */
 SDL_SetRenderDrawColor(ren,0,0,0,255);
 SDL_RenderClear(ren);
}
static void draw(void){
 clear_backbuffer();
 SDL_UpdateTexture(screen_tex,NULL,frame,SW*(int)sizeof(uint32_t));
 SDL_RenderCopy(ren,screen_tex,NULL,NULL);
 if(!iso_enabled&&!inv&&!chat_open&&!show_journal&&!field_screen)browser_hand();
 char line[160];
 uint32_t paper=0xfff1dfbb,tan=0xffddab72,muted=0xffa6b2a9;
 HudTheme field=hud_theme();hud_location(field);
 if(!inv){
#if defined(__ANDROID__) || defined(VF_VITA)
  if(iso_enabled&&iso_pointer&&!chat_open&&!show_journal&&!field_screen){
   int x=(int)(iso_pointer_x*WW/SW),y=(int)(iso_pointer_y*WH/SH);
   rect(x-4,y-4,9,9,0xdd1a2729);rect(x-2,y-2,5,5,0xffffe596);rect(x-1,y-1,3,3,0xff1a2729);
  }
#endif
#ifndef __ANDROID__
  if(!iso_enabled)hud_cross();
  hud_desktop_bottom(field);
#else
  if(!iso_enabled){rect(477,267,6,6,0xdd152321);rect(479,269,2,2,0xfff4eed7);}
  rect(222,469,516,67,0xda1a2224);
  for(int i=0;i<9;i++){
   box(229+i*56,491,51,40,&state.bag[i],i==slot);
   snprintf(line,sizeof(line),"%d",i+1);label(264+i*56,492,line,muted,1,1);
  }
  if(hud_condition(line,sizeof(line)))hud_text_card((WW-hud_width(line)-14)/2,438,line,field.panel,field.paper);
#endif
  if(state.route_kind&&!state.dimension){
   const char *name=state.route_kind==2?"Обсерватория":state.route_kind==3?"Покинутый лагерь":"Поселение";
   double dx=state.route_x+.5-state.x,dz=state.route_z+.5-state.z;
   const char *const dir[]={"С","СВ","В","ЮВ","Ю","ЮЗ","З","СЗ"};
   int d=((int)lround(atan2(dx,-dz)*1.27323954473516)+8)%8;
   snprintf(line,sizeof(line),"%s  %s  %.0f м  X %d  Z %d",name,dir[d],hypot(dx,dz),state.route_x,state.route_z);
   rect(225,65,510,27,0xda1a2224);label(237,72,line,paper,1,65);
  }
#ifdef __ANDROID__
  if(state.oxygen<19.9){
   label(238,444,"ВОЗДУХ",paper,1,7);
   rect(238,457,126,4,0xff254453);
   rect(238,457,(int)(126*clip((float)state.oxygen/20,0,1)),4,0xff8fd8e8);
  }
  label(238,471,"HP",paper,1,2);label(489,471,"ЕДА",paper,1,3);
  rect(270,477,178,5,0xff534049);rect(525,477,178,5,0xff57503d);
  rect(270,477,(int)(178*clip((float)state.hp/20,0,1)),5,0xffd87f77);
  rect(525,477,(int)(178*clip((float)state.food/20,0,1)),5,tan);
  rect(40,341,147,131,0xa4253538);
  rect(99+(int)(move_x*36),393+(int)(move_y*36),26,26,0xdce1bc8a);
  rect(785,358,76,64,0xc82f403e);label(800,381,"КОПАТЬ",paper,1,10);
  rect(871,358,76,64,0xc82f403e);label(878,381,"ДЕЙСТВИЕ",paper,1,10);
  rect(785,286,76,62,touch_run?0xe27a936d:0xc82f403e);label(802,307,"БЕГ",paper,1,8);
  rect(871,286,76,62,touch_crouch?0xe27a936d:0xc82f403e);label(875,307,"ПРИСЕСТЬ",paper,1,10);
  rect(785,432,76,64,0xc82f403e);label(795,455,"БРОСИТЬ",paper,1,10);
  rect(871,432,76,64,0xc82f403e);label(882,455,"ПРЫЖОК",paper,1,10);
  rect(862,17,84,42,0xe12f403e);label(876,30,"РЮКЗАК",paper,1,10);
  rect(348,17,101,42,0xe12f403e);label(369,30,"МЕНЮ",paper,1,10);
  rect(545,17,90,42,0xe12f403e);label(563,30,iso_enabled?"2.5D":eye_enabled?"2D":"3D",paper,1,10);
  if(!iso_enabled&&!eye_enabled){rect(459,17,78,42,0xe12f403e);hud_text(467,31,fast_3d?"ЭКО":"3D HD",paper,HF_BOLD);}
  if(zone==4||zone==1){
   rect(749,17,47,42,0xe12f403e);label(755,30,"ЧАТ",paper,1,4);
   rect(798,17,52,42,0xe12f403e);label(803,30,"ЖУРН.",paper,1,5);
  }
#else
  if(hud_details){
   hud_card(18,482,228,40,field.panel);
   label(24,486,"E Рюкзак  Q Бросить",field.paper,1,26);
   label(24,504,"T Чат   J Журнал",field.muted,1,26);
  }
#endif
  if(state.target&&state.progress>.015){
   snprintf(line,sizeof(line),"%s · %d%%",state.target_name[0]?friendly(state.target_name):"Добыча",(int)lround(state.progress*100));
   int w=SDL_min(300,SDL_max(112,hud_width(line)+18)),x=(WW-w)/2;
#ifdef __ANDROID__
   int top=278;
#else
   int top=234;
#endif
   hud_card(x,top,w,22,field.panel);hud_text((WW-hud_width(line))/2,top+2,line,field.paper,HF_BODY);
   rect(x+7,top+18,w-14,2,0xff54655e);
   rect(x+7,top+18,(int)((w-14)*clip((float)state.progress,0,1)),2,field.accent);
  }
#ifdef __ANDROID__
  if(state.bag[slot].count){
   const char *n=friendly(state.bag[slot].id);
   rect(388,440,242,23,0xce182022);label(397,443,n,paper,1,28);
  }
#endif
 }else if(pane==VS_TRADE){
  trade_draw(paper,muted,tan);
 }else if(pane==VS_CHEST||pane==VS_KILN){
  storage_draw(paper,muted,tan);
 }else{
  rect(0,0,WW,WH,0xa8101d19);
  rect(OX,OY,642,465,0xff708574);
  rect(OX+1,OY+1,640,463,0xff1b302a);
  rect(181,82,600,1,0x32ffffff);
  label(201,55,station?"ВЕРСТАК  /  3 x 3":"РЮКЗАК  /  2 x 2",paper,2,30);
  rect(545,51,135,29,0xff3a4d49);label(551,57,recipe_book?"Сетка":"Рецепты",paper,1,15);
  if(recipe_book)book_draw(paper,muted,tan);
  else{
  label(423,117,"РЕЗУЛЬТАТ",muted,1,15);
  label(362,167,">>",tan,2,3);
  int w=grid_width();
  for(int j=0;j<w;j++)for(int i=0;i<w;i++){
   int v=grid[j*3+i];VFStack s={0};if(v>=0){s=state.bag[v];s.count=1;}
   box(CRAFTX+i*CX,CRAFTY+j*CX,49,49,&s,v>=0&&v==selected);
  }
  int num=0,v=result(&num);VFStack output={0};
  if(v>=0){snprintf(output.id,sizeof(output.id),"%s",recipe[v].id);output.count=recipe[v].count;}
  box(RESULTX,RESULTY,77,54,&output,v>=0);
  if(v>=0){
   label(516,156,friendly(recipe[v].id),paper,1,29);
   label(516,180,"ЛКМ: изготовить",tan,1,29);
   if(num>1){rect(509,195,208,25,0xff364c45);label(516,199,"Другой рецепт >",muted,1,29);}
  }else label(516,163,"Выложи ингредиенты",muted,1,29);
  if(selected>=0)label(516,223,friendly(state.bag[selected].id),tan,1,29);
  label(201,272,"Выбери предмет внизу. Нажми ячейку сетки: 1 шт.",muted,1,69);
  }
  bag_caption(201,295,paper);
  rect(590,289,158,25,0xff344341);
  label(599,294,transfer_amount==1?"Перенос: 1":transfer_amount==2?"Половина":"Вся стопка",paper,1,25);
  for(int r=0;r<4;r++)for(int c=0;c<9;c++){
   int v2=r==3?c:(r+1)*9+c;
   box(BAGX+c*BX,BAGY+r*BY,54,34,&state.bag[v2],v2==selected);
  }
#ifdef __ANDROID__
  rect(691,51,91,29,0xff3a4d49);label(701,57,"ЗАКРЫТЬ",paper,1,10);
  label(201,476,recipe_book?(station?"Дверь: 6 дубовых досок → 2 двери":"Двери, печь и инструменты: открой верстак"):(station?"Верхний ряд + 2 палки: кирка":"Бревно в любую ячейку: доски"),muted,1,71);
#else
  label(201,476,recipe_book?(station?"E / ESC   Дверь: 6 дубовых досок → 2 двери":"E / ESC   Двери, печь и инструменты: открой верстак"):(station?"E / ESC  закрыть     Верхний ряд + 2 палки: кирка":"E / ESC  закрыть     Бревно в любую ячейку: доски"),muted,1,71);
#endif
 }
 if(inv&&zone==4){rect(800,20,146,42,state.pvp?0xff75483e:0xff344341);label(810,33,state.pvp?"PvP: ВКЛ.":"PvP: ВЫКЛ.",0xfff5ead3,1,18);}
 if(inv&&inv_drag.active&&inv_drag.moved)box((int)clip((float)inv_drag.x-18,0,WW-36),(int)clip((float)inv_drag.y-18,0,WH-36),36,36,&inv_drag.item,1);
 int nowshow=status[0]&&((double)SDL_GetTicks64()/1000)<status_until;
 if(!inv&&state.actor_target){
  const char *target=state.actor_target==13?"Огненный дозорный":state.actor_target==14?"Базальтовый рыцарь":state.actor_target==15?"Страж бастиона":state.actor_target==16?"Скелет-лучник":state.actor_target==19?"Житель":state.actor_target>=8?profession_label(state.actor_target):state.actor_target==1?"Зомби":state.actor_target==2?"Кабан":state.actor_target==3?"Овца":"Корова";
  char target_info[90];
  if((state.actor_target>=8&&state.actor_target<=12)||state.actor_target==19)snprintf(target_info,sizeof(target_info),"%s  /  обмен и поручения",target);
  else snprintf(target_info,sizeof(target_info),"%s  /  %.0f HP",target,state.actor_hp);
  rect(323,306,324,24,0xdd223331);label(335,310,target_info,paper,1,38);
 }
 if(!inv&&!chat_open&&!show_journal&&!field_screen&&!settings_screen){
  char prompt[180];if(hud_interaction(prompt,sizeof(prompt))){
   int w=hud_width(prompt)+14;hud_text_card((WW-w)/2,363,prompt,field.panel,field.paper);
  }
 }
 if(show_journal&&(state.world_gen||zone==4)&&!inv)journal(paper,muted,tan);
 if((zone==1||zone==4)&&!inv){
  if(!field_screen)chat_panel(paper);
  if(state.field.available)field_hud();
  if(state.quest.active&&!inv&&!field_screen){
   VFQuestDef d=vf_quest_def(state.quest.active);
   if(d.goal){char qt[160];snprintf(qt,sizeof(qt),"Квест: %s %d/%d  /  X %d Z %d",friendly(d.cost),state.quest.progress,d.goal,state.quest.x,state.quest.z);
    rect(15,156,380,24,0xe2263a2d);rect(15,156,2,24,0xffe4c57f);label(22,160,qt,0xfff6e1aa,1,45);}
  }
#ifdef __ANDROID__
  if(state.field.available&&!chat_open&&!field_screen){rect(650,17,98,42,0xe12f403e);label(655,30,"ПОРУЧЕНИЯ",paper,1,10);}
#endif
 }
 if(field_screen)field_draw();
 const char *notice=nowshow?status:state.notice[0]?state.notice:state.afk?"AFK: урон и голод на паузе":"";
 if(notice[0]){
  int sy=inv?(pane>=VS_CHEST?2:16):405;
  rect(179,sy,602,23,0xee233033);label(191,sy+3,notice,paper,1,72);
 }
#ifdef VF_VITA
 if(inv){rect((int)pointer_x-4,(int)pointer_y,9,1,0xffffffff);rect((int)pointer_x,(int)pointer_y-4,1,9,0xffffffff);}
#endif
 if(settings_screen)settings_draw();
 if(!inv&&!field_screen&&!settings_screen)combat_hud((double)SDL_GetTicks64()/1000.);
 SDL_RenderPresent(ren);
}
static void menu_draw(void){
 clear_backbuffer();
 static SDL_Texture *title;
 if(!title){
  title=SDL_CreateTexture(ren,SDL_PIXELFORMAT_RGB565,SDL_TEXTUREACCESS_STATIC,384,216);
  if(title){SDL_UpdateTexture(title,NULL,vf_title_image,384*2);SDL_SetTextureScaleMode(title,SDL_ScaleModeLinear);}
 }
 if(title)SDL_RenderCopy(ren,title,NULL,NULL);
 else rect(0,0,WW,WH,0xff182e29);
 rect(145,85,670,374,0xad172e29);rect(145,85,670,2,0xffe7bc65);
 label(185,118,"VOXEL FRONTIER",0xfff4eed7,3,22);
 label(187,177,"ДИКИЕ ЗЕМЛИ   /   NATIVE 1.3.2",0xffe7bc65,1,43);
 if(zone==0){
  rect(185,216,590,54,0xff36514b);
  label(209,228,"ОДИНОЧНАЯ ИГРА",0xfff4e5ca,2,26);
  label(209,251,"Выбрать или создать мир",0xffa8c4b5,1,55);
  rect(185,278,590,54,0xff435d70);
#ifdef VF_VITA
  label(209,291,"КООП: ПОЗЖЕ",0xfff4e5ca,2,31);
#else
  label(209,290,"ИГРАТЬ С ДРУЗЬЯМИ",0xfff4e5ca,2,31);
  label(209,313,"Войти по приглашению в комнату",0xffb6cae0,1,66);
#endif
  rect(185,340,590,46,0xff4c4c3d);label(209,353,"НОВЫЙ МИР",0xfff4e5ca,2,31);
  rect(185,394,590,40,0xff344341);label(209,405,"НАСТРОЙКИ",0xfff4e5ca,1,31);
 }else if(zone==5){
  label(187,219,"СОЗДАТЬ С НУЛЯ",0xfff4e5ca,2,31);
  label(187,247,"СИД МИРА (0 - 4294967295)",0xfff4e5ca,1,64);
  rect(185,269,590,42,0xff111b1d);
  label(202,282,*seed_text?seed_text:"Пусто: случайный сид",0xfff4e5ca,1,68);
  rect(185,325,275,49,0xff435d70);label(213,339,"СОЗДАТЬ",0xfff4e5ca,2,28);
  rect(476,325,299,49,0xff344341);label(503,339,"НАЗАД",0xfff4e5ca,2,28);
  label(188,389,"Баланс: плавнее рельеф, ресурсы и поселения.",0xffa7c3b1,1,68);
  label(188,407,"Каждый новый мир создаётся отдельно.",0xffa7c3b1,1,68);
 }else if(zone==6){
  label(187,211,"МОИ МИРЫ",0xfff4e5ca,2,31);
  if(world_count==0)label(201,254,"Нет сохранений. Создай новый мир.",0xffa7c3b1,1,65);
  for(int i=0;i<4&&world_page*4+i<world_count;i++){
   int j=world_page*4+i,y=244+i*31;
   VFWorldEntry *e=&world_entries[j];char line[112];
   size_t base_length=strlen(save_name);
   const char *suffix=!strncmp(e->path,save_name,base_length)&&e->path[base_length]=='.'?e->path+base_length+1:NULL;
   char distinct[40];snprintf(distinct,sizeof(distinct),"основной");
   if(suffix){const char *ordinal=strchr(suffix,'.');unsigned long long number=ordinal?strtoull(ordinal+1,NULL,10)+1ull:1ull;
    snprintf(distinct,sizeof(distinct),"копия %llu",number);}
   if(e->seed_known)snprintf(line,sizeof(line),"%s  Сид %u  /  %s%s",j==0?"Текущий":"Мир",e->seed,distinct,e->balanced?" / Баланс":"");
   else snprintf(line,sizeof(line),"%s  /  %s",j==0?"Текущий":"Мир",distinct);
   rect(185,y,590,28,j==0?0xff49675a:0xff344341);label(199,y+6,line,0xfff4e5ca,1,70);
  }
  rect(185,374,275,29,0xff49675a);label(198,380,"НОВЫЙ МИР",0xfff4e5ca,1,30);
  rect(476,374,299,29,0xff344341);label(492,380,"НАЗАД",0xfff4e5ca,1,30);
  char pages[30];snprintf(pages,sizeof(pages),"%d / %d",world_page+1,world_count?(world_count+3)/4:1);
  rect(185,408,112,28,0xff344341);label(200,413,"<",0xfff4e5ca,1,12);
  label(437,413,pages,0xffa7c3b1,1,15);
  rect(663,408,112,28,0xff344341);label(681,413,">",0xfff4e5ca,1,12);
 }else{
#ifndef VF_VITA
  if(zone==2){
   label(187,207,"ИМЯ",0xfff4e5ca,1,10);
   rect(185,226,590,34,editing_name?0xff334946:0xff111b1d);
   label(202,234,profile_name,0xfff4e5ca,1,32);
   if(join_direct){
    label(187,267,"ЛОКАЛЬНЫЙ ХОСТ (ТОЛЬКО ЭТОТ ПК)",0xfff4e5ca,1,65);
    rect(185,286,590,36,0xff111b1d);label(202,296,"http://127.0.0.1:8081  /  -peer-local",0xffa8c4b5,1,60);
   }else{
    label(187,267,"ГОСТЕВАЯ ССЫЛКА ИЛИ КОД",0xfff4e5ca,1,65);
    rect(185,286,450,36,editing_name?0xff111b1d:0xff334946);
    if(*join_text){char mask[41];size_t n=strlen(join_text);if(n>40)n=40;memset(mask,'*',n);mask[n]=0;label(202,296,mask,0xfff4e5ca,1,40);}
    else label(202,296,"Код или ссылка от ведущего",0xffa8c4b5,1,46);
    rect(642,286,133,36,0xff344341);label(651,296,"ВСТАВИТЬ",0xfff4e5ca,1,13);
   }
   rect(185,338,195,42,0xff435d70);label(202,348,join_fresh?"НОВЫЙ ВХОД":"ВОЙТИ / ПОВТОР",0xfff4e5ca,1,22);
   rect(389,338,190,42,0xff344341);label(401,348,"ПРОВЕРИТЬ СВЯЗЬ",0xfff4e5ca,1,25);
   rect(589,338,186,42,0xff344341);label(603,348,"НАЗАД",0xfff4e5ca,1,20);
   label(188,388,join_phase_label(join_phase),0xffa8c4b5,1,72);
   if((join_direct?direct_token:profile_token)[0]){
    rect(185,410,298,23,0xff304644);
    label(193,413,join_fresh?"Новое имя и профиль: да":"Старый профиль: сохранить",0xffa8c4b5,1,36);
   }
#ifndef __ANDROID__
   rect(502,410,273,23,0xff344341);label(509,413,join_direct?"РЕЖИМ: ЛОКАЛЬНЫЙ ХОСТ":"РЕЖИМ: HTTPS-КОМНАТА",0xfff4e5ca,1,32);
#endif
  }else{
   label(187,224,join_probe?"ПРОВЕРКА СВЯЗИ":"ПОДКЛЮЧАЮСЬ К КОМНАТЕ",0xfff4e5ca,1,65);
   rect(185,253,590,50,0xff111b1d);
   int phase=vn_relay_phase();
   label(202,268,join_cancelled?"Останавливаю запрос…":phase==VN_RELAY_ONLINE&&!join_probe?
       "Проверяю приглашение и профиль":join_phase_label(phase),0xffa8c4b5,1,68);
   rect(185,338,200,42,0xff344341);label(200,348,"ОТМЕНА",0xfff4e5ca,1,20);
  }

#endif
 }
 if(status[0])label(188,441,status,0xffedbd8a,1,74);
 if(settings_screen)settings_draw();
 SDL_RenderPresent(ren);
}
static void world_menu(void){
 char err[VF_TEXT]={0};world_count=vf_list_worlds(save_name,world_entries,sizeof(world_entries)/sizeof(*world_entries),err);
 world_page=0;zone=6;status[0]=0;SDL_StopTextInput();
 if(world_count<0){world_count=0;notify(err);}
}
static void new_world_menu(void){zone=5;status[0]=0;seed_text[0]=0;SDL_StartTextInput();}
static void enter_play(void){
 scene_reset();
 SDL_StopTextInput();zone=1;settings_shake_power=0;combat_feedback=(VFCombatFeedback){0};inv=show_journal=chat_open=0;solo_chat_count=0;chat_preview_until=chat_seen_seq=0;slot=0;loaded=0;iso_ready=eye_ready=0;vf_state(&state);clear_grid();status[0]=0;recipe_count=vf_recipes(recipe,VF_RECIPES);
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(iso_enabled?SDL_FALSE:SDL_TRUE);
#endif
}
static void open_world_index(int index){
 if(index<0||index>=world_count)return;
 char err[VF_TEXT]={0};
 if(vf_open_existing(world_entries[index].path,err))enter_play();else notify(err);
}
static void enter_solo(void){
 if(zone==0){world_menu();return;}
 if(zone==6){if(world_count)open_world_index(world_page*4);else new_world_menu();return;}
 if(zone!=5)return;
 char err[VF_TEXT]={0},path[2048];uint32_t seed=184763u;
 if(seed_text[0]){
  char *end=NULL;errno=0;unsigned long long n=strtoull(seed_text,&end,10);
  if(errno||!end||*end||n>UINT32_MAX){notify("Сид: число от 0 до 4294967295");return;}
  seed=(uint32_t)n;
 }else seed=(uint32_t)(SDL_GetPerformanceCounter()^(SDL_GetTicks64()*2654435761u));
 if(vf_create_world(save_name,seed,path,sizeof(path),err))enter_play();else notify(err);
}
#ifndef VF_VITA
static void coop_page(void){
#ifndef __ANDROID__
 join_direct=0;
#endif
 editing_name=0;zone=2;status[0]=0;join_phase=VN_RELAY_UNKNOWN;join_fresh=0;SDL_StartTextInput();
}
static void coop_begin(int probe){
 char err[VF_TEXT]={0};
 const char *previous=join_fresh?"":(join_direct?direct_token:profile_token);
 int ok;
#ifndef __ANDROID__
 if(join_direct)ok=probe?vn_check_direct(err):vn_start_direct(profile_name,previous,err);
 else
#endif
 ok=probe?vn_check_relay(NULL,err):vn_start_named(join_text,NULL,profile_name,previous,err);
 if(ok){zone=3;join_probe=probe;join_cancelled=0;status[0]=0;SDL_StopTextInput();}
 else notify(err);
}
#ifndef __ANDROID__
static void coop_toggle_direct(void){
 join_direct=!join_direct;join_fresh=0;join_phase=VN_RELAY_UNKNOWN;status[0]=0;editing_name=join_direct;
}
#endif
static void coop_paste(void){
 char *text=SDL_GetClipboardText();char normalized[41];
 if(text&&vn_invite_code(text,normalized)){snprintf(join_text,sizeof(join_text),"%s",normalized);editing_name=0;status[0]=0;}
 else notify("В буфере нет гостевого кода или ссылки комнаты.");
 SDL_free(text);
}
static void coop_cancel(void){join_cancelled=1;vn_cancel();}
#endif
static void menu_click(int x,int y){
 if(zone==0&&x>=185&&x<=775){
  if(y>=216&&y<=270)world_menu();
#ifndef VF_VITA
  else if(y>=278&&y<=332)coop_page();
#endif
  else if(y>=340&&y<=386)new_world_menu();
  else if(y>=394&&y<=434)settings_open(0);
 }else if(zone==6&&x>=185&&x<=775){
  if(y>=244&&y<368){int row=(y-244)/31;open_world_index(world_page*4+row);}
  else if(y>=374&&y<=403){if(x<=460)new_world_menu();else if(x>=476){zone=0;status[0]=0;}}
  else if(y>=408&&y<=436){if(x<=297&&world_page>0)world_page--;else if(x>=663&&(world_page+1)*4<world_count)world_page++;}
 }else if(zone==5){
  if(x>=185&&x<=775&&y>=269&&y<=311)SDL_StartTextInput();
  if(y>=325&&y<=374){if(x>=185&&x<=460)enter_solo();else if(x>=476&&x<=775)world_menu();}
 }
#ifndef VF_VITA
 else if(zone==2&&x>=185&&x<=775){
  if(y>=226&&y<=260){editing_name=1;SDL_StartTextInput();}
  else if(!join_direct&&y>=286&&y<=322){if(x>=642)coop_paste();else{editing_name=0;SDL_StartTextInput();}}
  else if(y>=338&&y<=380){
   if(x<=380)coop_begin(0);else if(x>=389&&x<=579)coop_begin(1);
   else if(x>=589){zone=0;memset(join_text,0,sizeof(join_text));SDL_StopTextInput();}
  }else if(y>=410&&y<=433&&x<=483&&(join_direct?direct_token:profile_token)[0])join_fresh=!join_fresh;
#ifndef __ANDROID__
  else if(y>=410&&y<=433&&x>=502)coop_toggle_direct();
#endif
 }else if(zone==3&&x>=185&&x<=385&&y>=338&&y<=380)coop_cancel();
#endif

}
static void menu_key(SDL_KeyboardEvent e,int *run){
 SDL_Keycode k=e.keysym.sym;
 if(k==SDLK_ESCAPE||k==SDLK_AC_BACK){
  if(zone==0)*run=0;
  else if(zone==5)world_menu();
#ifndef VF_VITA
  else if(zone==3)coop_cancel();
#endif
  else if(zone==2||zone==6){zone=0;status[0]=0;memset(join_text,0,sizeof(join_text));SDL_StopTextInput();}
  return;
 }
 if(zone==0&&k==SDLK_1){enter_solo();return;}
#ifndef VF_VITA
 if(zone==0&&k==SDLK_2){coop_page();return;}
#endif
 if(zone==0&&k==SDLK_3){new_world_menu();return;}
 if(zone==0&&k==SDLK_4){settings_open(0);return;}
 if(zone==6){
  if(k==SDLK_RETURN){enter_solo();return;}
  if(k==SDLK_n){new_world_menu();return;}
  if(k==SDLK_LEFT&&world_page>0)world_page--;
  if(k==SDLK_RIGHT&&(world_page+1)*4<world_count)world_page++;
  if(k>=SDLK_1&&k<=SDLK_4)open_world_index(world_page*4+k-SDLK_1);
  return;
 }
 if(zone==5){
  if(k==SDLK_RETURN)enter_solo();
  if(k==SDLK_BACKSPACE){size_t n=strlen(seed_text);if(n)seed_text[n-1]=0;}
  if(k==SDLK_v&&(e.keysym.mod&(KMOD_CTRL|KMOD_GUI))){
   char *s=SDL_GetClipboardText();
   if(s){size_t n=strcspn(s,"\r\n");if(n<sizeof(seed_text)&&strspn(s,"0123456789")>=n){memcpy(seed_text,s,n);seed_text[n]=0;}SDL_free(s);}
  }
  return;
 }
 if(zone!=2)return;
#ifndef VF_VITA
 if(k==SDLK_RETURN){if(!join_direct&&editing_name&&!join_text[0])editing_name=0;else coop_begin(0);return;}
 if(k==SDLK_F5){coop_begin(1);return;}
 #ifndef __ANDROID__
 if(k==SDLK_F6){coop_toggle_direct();return;}
#endif
 if(k==SDLK_TAB){if(!join_direct)editing_name=!editing_name;return;}
 char *dst=editing_name?profile_name:join_text;
 size_t cap=editing_name?sizeof(profile_name):sizeof(join_text);
 if(k==SDLK_BACKSPACE){size_t n=strlen(dst);if(n){--n;while(n&&((unsigned char)dst[n]&0xc0)==0x80)n--;dst[n]=0;}}
 if(k==SDLK_v&&(e.keysym.mod&(KMOD_CTRL|KMOD_GUI))){
  if(!editing_name){if(!join_direct)coop_paste();return;}
  char *txt=SDL_GetClipboardText();
  if(txt){size_t n=strcspn(txt,"\r\n");if(n<cap){memcpy(dst,txt,n);dst[n]=0;}SDL_free(txt);}
 }
#endif
}
static void menu_text(const char *s){
 if(zone==5){size_t n=strlen(seed_text);for(;*s&&n<sizeof(seed_text)-1;s++)if(*s>='0'&&*s<='9')seed_text[n++]=*s;seed_text[n]=0;return;}
#ifndef VF_VITA
 if(editing_name){
  size_t n=strlen(profile_name),q=strlen(s);
  if(n+q<sizeof(profile_name))memcpy(profile_name+n,s,q+1);
  return;
 }
#endif
#ifndef VF_VITA
 if(join_direct)return;
#endif
 size_t n=strlen(join_text);
 for(;*s&&n<sizeof(join_text)-1;s++)if((unsigned char)*s>=32&&(unsigned char)*s<127)join_text[n++]=*s;
 join_text[n]=0;
}
static int smoke(char *msg) {
 VFState before,after;vf_state(&before);refill();
 VFInput in={.forward=1,.slot=0};
 for(int i=0;i<14;i++)vf_tick(&in,4);
 vf_state(&after);
 if(hypot(after.x-before.x,after.z-before.z)<1)return fprintf(stderr,"smoke: no movement\n"),0;
 in.forward=0;in.pitch=-1.5f;in.attack=1;
 for(int i=0;i<18;i++)vf_tick(&in,4);
 vf_state(&after);
 if(after.revision==before.revision)return fprintf(stderr,"smoke: no blocks mined\n"),0;
 state=after;refill();world(0,-.45f);draw();
 uint32_t pixels=0;
 for(int i=0;i<SW*SH-1;i++)if(frame[i]!=frame[i+1])pixels++;
 if(pixels<100)return fprintf(stderr,"smoke: no visible terrain\n"),0;
 if(!vf_close(msg))return 0;
 printf("Native SDL smoke OK: moved %.2f; mined %llu; rendered %u color transitions; saved.\n",
  hypot(after.x-before.x,after.z-before.z),(unsigned long long)(after.revision-before.revision),pixels);
 return 1;
}
#ifdef VF_CORE_ENTRY
int vf_legacy_app_run(int argc,char **argv){
#else
int main(int argc,char **argv){
#endif
 if(argc==3&&!strcmp(argv[1],"--list-import")){
  char msg[VF_TEXT]={0};int n=vf_list_import_profiles(argv[2],NULL,0,msg);
  if(n<0){fprintf(stderr,"%s\n",msg);return 1;}
  if(!n){puts("В сохранении нет персонажей для переноса.");return 0;}
  VFImportProfile *profiles=calloc((size_t)n,sizeof(*profiles));
  if(!profiles){fputs("Недостаточно памяти\n",stderr);return 1;}
  int read=vf_list_import_profiles(argv[2],profiles,(size_t)n,msg);
  if(read!=n){free(profiles);fprintf(stderr,"%s\n",*msg?msg:"Сохранение изменилось; повтори команду.");return 1;}
  for(int i=0;i<n;i++)printf("%zu: %s (X %.1f Y %.1f Z %.1f, HP %.1f, %d занятых ячеек)\n",
   profiles[i].index,profiles[i].name,profiles[i].x,profiles[i].y,profiles[i].z,profiles[i].hp,profiles[i].used_slots);
  free(profiles);return 0;
 }
 if(argc==5&&!strcmp(argv[1],"--import-go")){
  char msg[VF_TEXT]={0},*end=NULL;errno=0;
  unsigned long long pick=strtoull(argv[4],&end,10);
  if(!*argv[4]||strspn(argv[4],"0123456789")!=strlen(argv[4])||errno||!end||*end||pick>SIZE_MAX){
   fputs("Укажи номер персонажа из --list-import\n",stderr);return 1;
  }
  if(!vf_import_go(argv[2],argv[3],(size_t)pick,msg)){
   fprintf(stderr,"Импорт не выполнен: %s\n",msg);return 1;
  }
  puts("Копия мира сохранена. Исходный файл не изменён. Храни новый файл и его .vfbase вместе.");
  return 0;
 }
 if(argc==2&&!strcmp(argv[1],"--help")){
  puts("VoxelFrontier Native\n  --list-import <старый.json>\n  --import-go <старый.json> <новый.vfs> <номер>\n  --world <существующий.vfs>\n  --new-world-menu\n  --coop-menu\n  --local-coop-menu");
  return 0;
 }
 int menu_new=argc==2&&!strcmp(argv[1],"--new-world-menu");
 int menu_coop=argc==2&&!strcmp(argv[1],"--coop-menu");
 int menu_local=argc==2&&!strcmp(argv[1],"--local-coop-menu");
#if defined(VF_VITA) || defined(__ANDROID__)
 if(menu_local){fputs("Локальный режим недоступен на этой платформе\n",stderr);return 1;}
#endif
#ifdef VF_VITA
 if(menu_coop){fputs("Кооп недоступен на этой платформе\n",stderr);return 1;}
#endif
 int selected_world=argc==3&&!strcmp(argv[1],"--world");
 int exact_smoke=argc==3&&!strcmp(argv[1],"--smoke-parity");
 int test=exact_smoke||(argc==3&&!strcmp(argv[1],"--smoke"));
#ifdef __ANDROID__
 SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");
 SDL_SetHint(SDL_HINT_ORIENTATIONS,"LandscapeLeft LandscapeRight");
#endif
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)<0){fprintf(stderr,"%s\n",SDL_GetError());return 1;}
 SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
#ifdef VF_VITA
 SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
 SDL_GameController *pad=NULL;
 for(int n=0;n<SDL_NumJoysticks()&&!pad;n++)if(SDL_IsGameController(n))pad=SDL_GameControllerOpen(n);
#endif
 SDL_Window *win=SDL_CreateWindow("Voxel Frontier / Native 1.3.2",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,WW,WH,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
 if(!win){fprintf(stderr,"%s\n",SDL_GetError());SDL_Quit();return 1;}
 ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
 if(!ren)ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
 if(!ren){fprintf(stderr,"%s\n",SDL_GetError());SDL_DestroyWindow(win);SDL_Quit();return 1;}
 SDL_RenderSetLogicalSize(ren,WW,WH);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);
 char save[2048],msg[VF_TEXT]={0};
 char *pref=test||selected_world?NULL:SDL_GetPrefPath("Voxel Frontier","Native Preview");
 int path=test||selected_world?snprintf(save,sizeof(save),"%s",argv[2]):pref?snprintf(save,sizeof(save),"%sfrontier-c.txt",pref):-1;
#ifdef __ANDROID__
 if(pref){
  size_t len=strlen(pref);while(len>1&&pref[len-1]=='/')len--;
  if(len>=sizeof(save)||!vf_set_private_dir(pref))path=-1;
  else path=snprintf(save,sizeof(save),"%.*s/frontier-c.txt",(int)len,pref);
 }
#elif !defined(_WIN32) && !defined(VF_VITA)
 /* Resolve only SDL's trusted app-private directory, never the user's
    explicit --world/import path. */
 if(pref){
  char *canonical=realpath(pref,NULL);
  if(canonical){path=snprintf(save,sizeof(save),"%s/frontier-c.txt",canonical);free(canonical);}
 }
#endif
 SDL_free(pref);
#ifdef VF_VITA
 if(!test&&!selected_world){sceIoMkdir("ux0:/data/VoxelFrontierNative",0777);path=snprintf(save,sizeof(save),"ux0:/data/VoxelFrontierNative/frontier-c.txt");}
#endif
 if(!screen_tex||path<0||(size_t)path>=sizeof(save)||((test||selected_world)&&!(selected_world?vf_open_existing(save,msg):exact_smoke?vf_open_parity_seed(save,184763u,msg):vf_open(save,msg)))){
  const char *err=*msg?msg:"Ошибка запуска SDL или папки сохранения";
  fprintf(stderr,"%s\n",err);SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Voxel Frontier",err,win);
  SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return 1;
 }
 snprintf(save_name,sizeof(save_name),"%s",save);
#ifndef VF_VITA
 if(!test&&!selected_world)load_profile();
#endif
 vf_state(&state);clear_grid();recipe_count=vf_recipes(recipe,VF_RECIPES);
 if(test){int ok=smoke(msg);render_workers_shutdown();SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return !ok;}
 settings_load(save_name);settings_apply(NULL,NULL);
 if(selected_world){zone=1;loaded=0;}
 else if(menu_new)new_world_menu();
#ifndef VF_VITA
 else if(menu_coop||menu_local){
  coop_page();
#ifndef __ANDROID__
  if(menu_local)coop_toggle_direct();
#endif
 }
#endif
 int run=1,attack=0,right=0;
 float yaw=0,pitch=-.04f;
 uint64_t applied_view=0;
 double previous=(double)SDL_GetTicks64()/1000,acc=0,last_save=previous;
 uint64_t last_present=0;
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(selected_world?SDL_TRUE:SDL_FALSE);
#endif
 while(run){
  uint64_t frame_started=SDL_GetTicks64();
  int local_activity=0;
  SDL_Event e;
  while(SDL_PollEvent(&e)){
   if(e.type==SDL_QUIT){
    if(zone==1){
     if(!vf_close(msg)){
      notify(msg);SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Не удалось сохранить мир",msg,win);
      continue;
     }
     zone=0;
    }
    run=0;break;
   }
   if(settings_screen&&e.type!=SDL_WINDOWEVENT
#ifdef __ANDROID__
      &&e.type!=SDL_APP_WILLENTERBACKGROUND&&e.type!=SDL_APP_DIDENTERFOREGROUND
#endif
     ){
    if(e.type==SDL_KEYDOWN)settings_key(e.key.keysym.sym,&yaw,&pitch);
    if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&e.button.which!=SDL_TOUCH_MOUSEID)
     settings_click(e.button.x,e.button.y,&yaw,&pitch);
    if(e.type==SDL_MOUSEWHEEL&&e.wheel.y)settings_change(settings_selected,e.wheel.y>0?1:-1);
#ifdef __ANDROID__
    if(e.type==SDL_FINGERDOWN){
     int w,h;float x,y;SDL_GetWindowSize(win,&w,&h);
     SDL_RenderWindowToLogical(ren,(int)(e.tfinger.x*w),(int)(e.tfinger.y*h),&x,&y);
     settings_click((int)x,(int)y,&yaw,&pitch);
    }
#endif
    continue;
   }
   if(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_F1&&
      !inv&&!chat_open&&(zone==0||zone==1||zone==4)){
    if(zone==1||zone==4)field_screen_set(1);
    settings_open(zone==1||zone==4);attack=right=0;continue;
   }
   if((zone==1||zone==4)&&focused&&
      (e.type==SDL_KEYDOWN||e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEWHEEL||
       e.type==SDL_FINGERDOWN||e.type==SDL_TEXTINPUT||e.type==SDL_CONTROLLERBUTTONDOWN))local_activity=1;
   if(chat_open&&(zone==1||zone==4)){
    if(e.type==SDL_TEXTINPUT)chat_input(e.text.text);
    if(e.type==SDL_KEYDOWN)chat_key(e.key.keysym.sym);
    if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&e.button.which!=SDL_TOUCH_MOUSEID)chat_click(e.button.x,e.button.y);
    if(e.type==SDL_MOUSEWHEEL&&e.wheel.y)chat_scroll(e.wheel.y>0?1:-1);
#ifdef __ANDROID__
    if(e.type==SDL_FINGERDOWN){int w,h;float x,y;SDL_GetWindowSize(win,&w,&h);SDL_RenderWindowToLogical(ren,(int)(e.tfinger.x*w),(int)(e.tfinger.y*h),&x,&y);chat_click((int)x,(int)y);}
#endif
    if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT)attack=0;
    if(e.type!=SDL_WINDOWEVENT)continue;
   }
   if((zone==1||zone==4)&&field_screen&&e.type!=SDL_WINDOWEVENT&&e.type!=SDL_QUIT){
    int hit=1;
    if(e.type==SDL_KEYDOWN&&!e.key.repeat&&(e.key.keysym.sym==SDLK_ESCAPE||e.key.keysym.sym==SDLK_AC_BACK)){
     field_screen_set(field_screen>=3?1:field_screen-1);attack=right=0;
    }
    if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT&&e.button.which!=SDL_TOUCH_MOUSEID)
     hit=field_click(e.button.x,e.button.y);
#ifdef __ANDROID__
    if(e.type==SDL_FINGERDOWN){
     int w,h;float x,y;SDL_GetWindowSize(win,&w,&h);
     SDL_RenderWindowToLogical(ren,(int)(e.tfinger.x*w),(int)(e.tfinger.y*h),&x,&y);
     hit=field_click((int)x,(int)y);
    }
#endif
    if(hit==2){
     if(zone==1&&!vf_close(msg)){notify(msg);continue;}
#ifndef VF_VITA
     if(zone==4){vn_stop();memset(join_text,0,sizeof(join_text));}
#endif
     field_reset();zone=0;attack=right=0;loaded=0;
    }
    continue;
   }
   if(zone==4&&!inv&&!show_journal&&e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_RETURN){chat_toggle(1);attack=0;continue;}
   if(zone!=1&&zone!=4){
    if(e.type==SDL_KEYDOWN&&!e.key.repeat)menu_key(e.key,&run);
    if(e.type==SDL_TEXTINPUT&&(zone==2||zone==5))menu_text(e.text.text);
    if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.which!=SDL_TOUCH_MOUSEID)menu_click(e.button.x,e.button.y);
#ifdef __ANDROID__
    if(e.type==SDL_FINGERDOWN){
     int w,h;float x,y;SDL_GetWindowSize(win,&w,&h);
     SDL_RenderWindowToLogical(ren,(int)(e.tfinger.x*w),(int)(e.tfinger.y*h),&x,&y);menu_click((int)x,(int)y);
    }
#endif
#ifdef VF_VITA
    if(e.type==SDL_CONTROLLERBUTTONDOWN&&e.cbutton.button==SDL_CONTROLLER_BUTTON_A)enter_solo();
    if(e.type==SDL_CONTROLLERBUTTONDOWN&&e.cbutton.button==SDL_CONTROLLER_BUTTON_START)run=0;
#endif
    continue;
   }
#ifdef VF_VITA
   if(e.type==SDL_CONTROLLERBUTTONDOWN){
    switch(e.cbutton.button){
    case SDL_CONTROLLER_BUTTON_Y:set_inventory(!inv);break;
    case SDL_CONTROLLER_BUTTON_START:
     if(!vf_close(msg)){notify(msg);break;}
     zone=0;run=0;break;
    case SDL_CONTROLLER_BUTTON_BACK:if(!inv&&!show_journal){iso_switch(&yaw,&pitch);settings_adopt_view();attack=right=0;}break;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:if(!inv)right=1;break;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:if(!inv)attack=1;break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:slot=(slot+8)%9;break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:slot=(slot+1)%9;break;
    case SDL_CONTROLLER_BUTTON_A:if(inv)craft_click((int)pointer_x,(int)pointer_y,SDL_BUTTON_LEFT);break;
    case SDL_CONTROLLER_BUTTON_X:if(inv)craft_click((int)pointer_x,(int)pointer_y,SDL_BUTTON_RIGHT);break;
    default:break;
    }
   }
   if(e.type==SDL_CONTROLLERBUTTONUP&&e.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)attack=0;
#endif
#ifdef __ANDROID__
   if(e.type==SDL_APP_WILLENTERBACKGROUND){focused=0;attack=0;moving=looking=hitting=jumping_touch=0;if(zone==1&&!vf_save(msg))notify(msg);}
   if(e.type==SDL_APP_DIDENTERFOREGROUND)focused=1;
   if(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERUP||e.type==SDL_FINGERMOTION){
    int width,height;float x,y;SDL_GetWindowSize(win,&width,&height);
    SDL_RenderWindowToLogical(ren,(int)(e.tfinger.x*width),(int)(e.tfinger.y*height),&x,&y);
    SDL_FingerID id2=e.tfinger.fingerId;
    if(e.type==SDL_FINGERDOWN){
     if(inv){
      if(x>=690&&x<=785&&y>=32&&y<=83)set_inventory(0);
      else craft_click((int)x,(int)y,SDL_BUTTON_LEFT);
     }else if(show_journal){
      journal_click((int)x,(int)y);
     }
     else if(x>=348&&x<=449&&y>=17&&y<=59){field_screen_set(1);attack=right=0;}
     else if(x>=545&&x<=635&&y>=17&&y<=59){
      if(!iso_enabled&&!eye_enabled)eye_switch(&yaw,&pitch);else iso_switch(&yaw,&pitch);
      settings_adopt_view();attack=right=hitting=moving=jumping_touch=looking=0;move_x=move_y=0;
     }
     else if(x>=459&&x<537&&y>=17&&y<=59&&!iso_enabled&&!eye_enabled){
      user_settings[NS_LOW]=fast_3d=!fast_3d;(void)settings_commit();notify(fast_3d?"Экономный 3D":"Полное разрешение 3D");
     }
     else if(x>=12&&x<210&&y>=8&&y<42){user_settings[NS_HUD]=hud_details=!hud_details;(void)settings_commit();}
     else if(x>=748&&x<=852&&y<82&&(zone==1||zone==4)){
      if(x<798)chat_toggle(1);else journal_toggle(1);
      attack=right=0;
      hitting=moving=jumping_touch=looking=0;
     }
     else if((zone==1||zone==4)&&state.field.available&&x>=650&&x<748&&y<82){field_screen_set(2);attack=right=0;}
     else if(x>852&&y<82)set_inventory(1);
     else if(x>=224&&x<735&&y>=490){slot=(int)(x-224)/57;slot=SDL_min(8,slot);}
     else if(x<203&&y>310&&!moving){moving=1;move_id=id2;base_x=x;base_y=y;}
     else if(x>=785&&x<863&&y>=286&&y<344){touch_run=!touch_run;touch_crouch=0;}
     else if(x>=871&&y>=286&&y<344){touch_crouch=!touch_crouch;touch_run=0;}
     else if(x>779&&x<863&&y>=344&&y<=429){hitting=1;hit_id=id2;}
     else if(x>=863&&y>=344&&y<=429)right=1;
     else if(x>=785&&x<863&&y>=432&&y<=496)action(VA_DROP,NULL,slot,0);
     else if(x>=863&&y>429){jumping_touch=1;jump_id=id2;}
     else if(!looking){looking=1;look_id=id2;if(iso_enabled)iso_cursor(x,y);}
    }else if(e.type==SDL_FINGERMOTION&&!inv){
     if(moving&&id2==move_id){move_x=clip((x-base_x)/45,-1,1);move_y=clip((y-base_y)/45,-1,1);}
     if(looking&&id2==look_id){
      if(iso_enabled)iso_cursor(x,y);
      else{yaw=remainderf(yaw+e.tfinger.dx*width*.0035f*user_settings[NS_SENS]/10,6.2831853f);pitch=clip(pitch-e.tfinger.dy*height*.0035f*user_settings[NS_SENS]/10,-1.55f,1.55f);}
     }
    }else if(e.type==SDL_FINGERUP){
     if(moving&&id2==move_id){moving=0;move_x=move_y=0;}
     if(looking&&id2==look_id)looking=0;
     if(hitting&&id2==hit_id)hitting=0;
     if(jumping_touch&&id2==jump_id)jumping_touch=0;
    }
    continue;
   }
#endif
   if(e.type==SDL_WINDOWEVENT){
    if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){inv_drag=(VFDrag){0};focused=0;attack=0;last_w_key=0;run_key=0;SDL_SetRelativeMouseMode(SDL_FALSE);}
    if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED){focused=1;if(!settings_screen&&!inv&&!field_screen&&!chat_open&&!iso_enabled&&!show_journal)SDL_SetRelativeMouseMode(SDL_TRUE);}
   }
   if(e.type==SDL_MOUSEMOTION&&inv)inventory_mouse_motion(e.motion.x,e.motion.y);
   if(e.type==SDL_MOUSEMOTION&&focused&&!inv&&!show_journal){
    if(iso_enabled)iso_cursor(e.motion.x,e.motion.y);
    else{
     yaw=remainderf(yaw+e.motion.xrel*.0022f*user_settings[NS_SENS]/10,6.2831853f);
     pitch=clip(pitch-e.motion.yrel*.0022f*user_settings[NS_SENS]/10,-1.55f,1.55f);
    }
   }
   if(e.type==SDL_MOUSEBUTTONDOWN){
    if(iso_enabled&&!inv&&!show_journal)iso_cursor(e.button.x,e.button.y);
    if(show_journal&&e.button.button==SDL_BUTTON_LEFT)journal_click(e.button.x,e.button.y);
    else if(inv&&e.button.which!=SDL_TOUCH_MOUSEID)inventory_mouse_down(e.button.x,e.button.y,e.button.button);
    else if(!show_journal&&e.button.button==SDL_BUTTON_LEFT)attack=1;
    else if(!show_journal&&e.button.button==SDL_BUTTON_RIGHT)right=1;
   }
   if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT){if(inv&&e.button.which!=SDL_TOUCH_MOUSEID)inventory_mouse_up(e.button.x,e.button.y);attack=0;}
   if(e.type==SDL_MOUSEWHEEL&&!inv){if(show_journal)journal_shift(e.wheel.y>0?-1:1);else slot=(slot+9+(e.wheel.y>0?8:1))%9;}
   if(e.type==SDL_KEYUP&&e.key.keysym.sym==SDLK_w)run_key=0;
   if(e.type==SDL_KEYDOWN&&!e.key.repeat){
    SDL_Keycode k=e.key.keysym.sym;
    if(!inv&&!show_journal&&!chat_open&&!field_screen&&k==SDLK_w){
     uint64_t ms=SDL_GetTicks64();
     run_key=last_w_key&&ms-last_w_key<=300;
     last_w_key=run_key?0:ms;
    }
    if(k==SDLK_LSHIFT||k==SDLK_RSHIFT||k==SDLK_s)run_key=0;
    if(k==SDLK_ESCAPE||k==SDLK_AC_BACK){
     if(show_journal){journal_toggle(0);}else if(inv)set_inventory(0);
     else if(zone==1||zone==4){field_screen_set(1);attack=right=0;}
     else{
       if(zone==1&&!vf_close(msg)){notify(msg);continue;}
#ifndef VF_VITA
       if(zone==4){vn_stop();memset(join_text,0,sizeof(join_text));}
#endif
       SDL_SetRelativeMouseMode(SDL_FALSE);zone=0;attack=0;loaded=0;continue;
     }
    }
    if(k==SDLK_F7&&(zone==1||zone==4)&&state.field.available&&!inv){field_screen_set(2);attack=right=0;}
    if(k==SDLK_e){show_journal=0;set_inventory(!inv);attack=0;}
#ifndef __ANDROID__
    if(k==SDLK_h&&!inv){user_settings[NS_HUD]=hud_details=!hud_details;(void)settings_commit();}
#endif
    if(k==SDLK_g&&(zone==1||zone==4)&&!inv){user_settings[NS_AUTOF]=autojump=!autojump;(void)settings_commit();notify(autojump?"Автопрыжок включён":"Автопрыжок выключен");}
    if(k==SDLK_r&&!inv&&state.route_history){
     int old_page=journal_page;journal_page=0;journal_select(0);journal_page=old_page;
    }
    if(show_journal&&(k==SDLK_PAGEUP||k==SDLK_PAGEDOWN)){journal_shift(k==SDLK_PAGEUP?-1:1);continue;}
    if(k==SDLK_q&&!inv&&!show_journal)action(VA_DROP,NULL,slot,0);
    if(k==SDLK_j&&(state.world_gen||zone==4)&&!inv){journal_toggle(!show_journal);attack=right=0;}
    if(k>=SDLK_1&&k<=SDLK_9)slot=k-SDLK_1;
    if(k==SDLK_F6&&focused&&!inv&&!show_journal&&!field_screen){iso_switch(&yaw,&pitch);settings_adopt_view();attack=right=0;}
    if(k==SDLK_F8&&focused&&!inv&&!show_journal&&!field_screen){eye_switch(&yaw,&pitch);settings_adopt_view();attack=right=0;}
    if(k==SDLK_F9&&focused&&!inv&&!show_journal&&!field_screen&&!eye_enabled&&!iso_enabled){
     user_settings[NS_LOW]=fast_3d=!fast_3d;(void)settings_commit();notify(fast_3d?"Экономный 3D":"Полное разрешение 3D");
    }
    if(k==SDLK_F5&&zone==1){if(vf_save(msg))notify("Мир сохранён");else notify(msg);}
    if(inv&&k==SDLK_BACKSPACE){clear_grid();selected=-1;}
   }
  }
  if(!run)break;
  double now=(double)SDL_GetTicks64()/1000;
  double dt=fmin(.25,fmax(0,now-previous));previous=now;
  acc=fmin(.25,acc+dt);
  int step=SDL_min(5,(int)(acc*60));if(step)acc-=step/60.;
#ifndef VF_VITA
  if(zone==3||zone==4){
   int connection=vn_ready(msg);
   if(zone==3&&join_cancelled&&connection==-2){
    vn_stop();zone=2;join_cancelled=0;join_phase=VN_RELAY_UNKNOWN;SDL_StartTextInput();
   }else if(zone==3&&connection==2){
    join_phase=vn_relay_phase();vn_stop();zone=2;SDL_StartTextInput();
   }else if(connection<0){
    int phase=vn_relay_phase();field_reset();if(chat_open)chat_toggle(0);vn_stop();
    zone=2;inv=0;attack=0;join_phase=phase;editing_name=0;join_fresh=0;notify(msg);
    SDL_SetRelativeMouseMode(SDL_FALSE);SDL_StartTextInput();
   }else if(zone==3&&connection==1){
    memset(&predictor,0,sizeof(predictor));coop_camera_ready=0;
    int saved_profile=save_profile(join_direct);
    zone=4;scene_reset();settings_shake_power=0;combat_feedback=(VFCombatFeedback){0};chat_open=0;chat_seen_seq=chat_preview_until=0;field_reset();loaded=0;iso_ready=eye_ready=0;inv=0;slot=0;attack=0;yaw=0;pitch=0;status[0]=0;
    recipe_count=vf_recipes(recipe,VF_RECIPES);if(!saved_profile)notify("Профиль в памяти; не удалось записать его на диск.");
#ifndef __ANDROID__
    SDL_SetRelativeMouseMode(iso_enabled?SDL_FALSE:SDL_TRUE);
#endif
   }
  }
#endif
  if(zone!=1&&zone!=4){menu_draw();SDL_Delay(16);continue;}
  const uint8_t *keys=SDL_GetKeyboardState(NULL);
  VFInput i={.slot=slot,.yaw=yaw,.pitch=pitch,.auto_jump=autojump,.active=local_activity};
  if(!inv&&focused&&!show_journal&&!chat_open&&!field_screen){
   if(!iso_enabled){
    yaw=remainderf(yaw+(keys[SDL_SCANCODE_RIGHT]-keys[SDL_SCANCODE_LEFT])*(float)(dt*1.8),6.2831853f);
    pitch=clip(pitch+(keys[SDL_SCANCODE_UP]-keys[SDL_SCANCODE_DOWN])*(float)(dt*1.4),-1.55f,1.55f);
   }
   i.yaw=yaw;i.pitch=pitch;i.forward=keys[SDL_SCANCODE_W]-keys[SDL_SCANCODE_S];i.strafe=keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A];
   i.attack=attack;i.jump=keys[SDL_SCANCODE_SPACE];i.sprint=run_key&&keys[SDL_SCANCODE_W];i.crouch=keys[SDL_SCANCODE_LSHIFT]||keys[SDL_SCANCODE_RSHIFT];
#ifdef __ANDROID__
   if(moving){i.forward=-move_y;i.strafe=move_x;}
   i.jump=i.jump||jumping_touch;i.attack=i.attack||hitting;i.sprint=i.sprint||touch_run;i.crouch=i.crouch||touch_crouch;
#endif
  }
#ifdef VF_VITA
  if(pad){
   if(inv){pointer_x=clip(pointer_x+axis(pad,SDL_CONTROLLER_AXIS_LEFTX)*(float)(dt*420),0,WW-1);
           pointer_y=clip(pointer_y+axis(pad,SDL_CONTROLLER_AXIS_LEFTY)*(float)(dt*420),0,WH-1);}
   else{
    float rx=axis(pad,SDL_CONTROLLER_AXIS_RIGHTX),ry=axis(pad,SDL_CONTROLLER_AXIS_RIGHTY);
    if(iso_enabled){
     if(rx||ry)iso_cursor(iso_pointer_x*WW/SW+rx*(float)(dt*420),iso_pointer_y*WH/SH+ry*(float)(dt*420));
    }else{
     yaw=remainderf(yaw+rx*(float)(dt*2.5),6.2831853f);
     pitch=clip(pitch-ry*(float)(dt*2),-1.55f,1.55f);
    }
    i.yaw=yaw;i.pitch=pitch;i.forward=-axis(pad,SDL_CONTROLLER_AXIS_LEFTY);i.strafe=axis(pad,SDL_CONTROLLER_AXIS_LEFTX);
    i.jump=SDL_GameControllerGetButton(pad,SDL_CONTROLLER_BUTTON_A);
   }
  }
#endif
  if(iso_enabled&&!inv&&focused&&!show_journal&&!chat_open&&!field_screen){
   if(iso_pointer)iso_aim(iso_pointer_x,iso_pointer_y,(float)(state.eye>0?state.eye:1.62),&yaw,&pitch);
   i.yaw=yaw;i.pitch=pitch;iso_move(&i);
  }
#ifndef VF_VITA
  VNMotion net_motion={0};VFMovePose net_anchor={0};double net_food=0;
  if(zone==4){
   vn_input(&i);vn_frame(&state,&net_motion);
   net_anchor=(VFMovePose){state.x,state.y,state.z,net_motion.vx,net_motion.vy,net_motion.vz,net_motion.ground,state.eye<1.5};
   net_food=state.food;
   if(vn_event(msg)){
    if(!strcmp(msg,"@workbench")){state.workbench=1;state.station=VS_BENCH;set_inventory(1);}
    else if(!strcmp(msg,"@chest")||!strcmp(msg,"@furnace")||!strcmp(msg,"@trade")){vn_state(&state);set_inventory(1);}
    else if(!strncmp(msg,"@field:",7))field_response(msg+7);
    else if(!strncmp(msg,"@chat:",6)){snprintf(chat_result,sizeof(chat_result),"%s",msg+6);if(!chat_open)notify(msg+6);}
    else notify(msg);
   }
  }else
#endif
  {vf_tick(&i,step);vf_state(&state);}
  if(right&&!inv){
   char err[VF_TEXT];
   if(mode_action(0,NULL,slot,0,err)){audio_sound(VF_AUDIO_USE);mode_state(&state);if(state.workbench||state.station>=VS_CHEST)set_inventory(1);}else notify(err);
   right=0;
  }
  if(zone==1&&state.view_seq!=applied_view){
   applied_view=state.view_seq;
   if(applied_view){yaw=(float)state.forced_yaw;pitch=(float)state.forced_pitch;}
  }else if(zone!=1)applied_view=0;
  if(inv&&station&&!state.workbench){clear_grid();station=0;pane=VS_NONE;}
  if(inv&&pane>=VS_CHEST&&state.station!=pane){storage_selected=selected=-1;pane=VS_NONE;}
  if(zone==1&&now-last_save>=30){if(!vf_save(msg))notify(msg);last_save=now;}
  refill();
  audio_walk((i.forward||i.strafe)&&!i.crouch&&!inv);
  hand_swing=fmaxf(0,hand_swing-(float)dt*3);
  if(i.attack&&hand_swing<=0){hand_swing=1;audio_sound(VF_AUDIO_HIT);}
#ifndef VF_VITA
  if(zone==4){
   /* Position stays authoritative in state. Speculation is used by world()
      only, never from input/actions or chunk/waypoint network selection. */
   mp_reconcile(&predictor,motion_voxel,net_anchor,net_motion.serial,net_motion.ack,net_motion.hard,
        net_motion.split,net_motion.tools,(double)net_motion.received_ms,(double)net_motion.rtt_ms,net_food);
   coop_camera_ready=predictor.ready;
   coop_camera=mp_advance(&predictor,motion_voxel,i,fmax(0,dt),now*1000);
  }
#endif
  int fresh_hit=combat_feedback.ready&&state.hit_seq>combat_feedback.hit_seq;
  vf_combat_feed(&combat_feedback,&state,now);
  settings_prev_hp=(float)state.hp;
  if(fresh_hit&&user_settings[NS_SHAKE]&&state.hit_damage>0)
   settings_shake_power=fminf(1.f,.35f+(float)state.hit_damage*.12f);
  settings_pulse(state.hp,dt);
  hint_yaw=yaw;uint64_t tick_present=SDL_GetTicks64();
  int repaint=focused||!last_present||tick_present-last_present>=100;
  if(repaint&&iso_enabled){
   uint64_t tick=SDL_GetTicks64();
   if(!iso_ready||tick-iso_last>=47){iso_world(yaw);combat_render(&(VFCombatCam){.iso=1},0);iso_last=tick;}
  }else if(repaint&&eye_enabled){
   uint64_t tick=SDL_GetTicks64();
   if(!eye_ready||tick-eye_last>=39){eye_world(yaw,pitch);eye_last=tick;}
  }else if(repaint){
  if(user_settings[NS_SHAKE]&&!field_screen&&!inv){
   float a=settings_shake_power*.012f;
   world(yaw+sinf((float)now*83)*a,clip(pitch+cosf((float)now*97)*a,-1.55f,1.55f));
  }else world(yaw,pitch);
 }
  if(repaint){draw();last_present=SDL_GetTicks64();}
  uint64_t elapsed=SDL_GetTicks64()-frame_started;
  if(elapsed<16)SDL_Delay((uint32_t)(16-elapsed));
  else SDL_Delay(1);
 }
 int ok=zone!=1||vf_close(msg);
#ifndef VF_VITA
 if(zone==3||zone==4)vn_stop();
#endif
 if(!ok)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Voxel Frontier",msg,win);
#ifdef VF_VITA
 if(pad)SDL_GameControllerClose(pad);
#endif
 if(audio_device)SDL_CloseAudioDevice(audio_device);
 render_workers_shutdown();SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();return !ok;
}
