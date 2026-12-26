/* Browser expanded galleries (caves.go), applied after woven caves and before
 * structures. Old-generation/no-gallery saves must not use this overlay. */
#ifndef VF_LEGACY_CAVES_BROWSER_H
#define VF_LEGACY_CAVES_BROWSER_H
#include "terrain-base-browser.h"
#include <stdlib.h>

enum { LC_RADIUS=38,LC_CELL=112,LC_MOUTH=-33,LC_CURRENT_GEN=14 };
typedef struct {int x,z,turn,entry,floor;uint32_t shape;} LCSite;
typedef struct {int x,z,rx,rz,floor,height,lush;} LCRoom;
typedef struct {int x,z,u,v,floor,end,width,height,lush;} LCTunnel;
typedef struct {int floor,ceiling,open,lush;} LCColumn;
/* Return true for any frozenArea or village/station/camp veto as defined in
 * findCaveSite; a caller must supply the callback for exact parity. */
typedef struct {
 uint32_t seed;
 int gen,caves_legacy;
 int (*protected_at)(void *ctx,int x,int z);
 void *ctx;
} LCWorld;
static inline int lc_min(int a,int b){return a<b?a:b;}
static inline int lc_max(int a,int b){return a>b?a:b;}
static inline BTPos lc_rotate(int x,int z,int turn){
 switch(turn){case 1:return (BTPos){-z,0,x};case 2:return (BTPos){-x,0,-z};
 case 3:return (BTPos){z,0,-x};default:return (BTPos){x,0,z};}
}
static inline BTPos lc_at(LCSite s,int u,int v){
 BTPos r=lc_rotate(u,v,s.turn);r.x+=s.x;r.z+=s.z;return r;
}
static inline int lc_find(const LCWorld *w,int cx,int cz,LCSite *site){
 for(int attempt=0;attempt<3;attempt++){
  uint32_t h=btr_hash(cx,87+attempt*149,cz,w->seed+733u);
  LCSite s={cx*LC_CELL+48+(int)(h>>7&15),cz*LC_CELL+48+(int)(h>>17&15),(int)(h>>30),0,10+(int)(h>>10&1),h};
  if(s.x-LC_RADIUS< -2048||s.x+LC_RADIUS>=2048||s.z-LC_RADIUS< -2048||s.z+LC_RADIUS>=2048)continue;
  if(w->protected_at&&w->protected_at(w->ctx,s.x,s.z))continue;
  int dry=1;
  for(int v=-35;v<=25&&dry;v+=5)for(int u=-25;u<=32;u+=5){
   BTPos p=lc_at(s,u,v);
   if(btr_height(w->seed,w->gen,p.x,p.z)<22){dry=0;break;}
  }
  if(!dry)continue;
  BTPos p=lc_at(s,0,LC_MOUTH-1);
  s.entry=btr_height(w->seed,w->gen,p.x,p.z);
  if(s.entry<23||s.entry-s.floor>28)continue;
  for(int v=LC_MOUTH-3;v<=LC_MOUTH;v++){
   p=lc_at(s,0,v);
   if(abs(btr_height(w->seed,w->gen,p.x,p.z)-s.entry)>1){dry=0;break;}
  }
  if(dry){*site=s;return 1;}
 }
 *site=(LCSite){0};return 0;
}
static inline void lc_shape(LCSite s,LCRoom rooms[3],LCTunnel tunnels[6]){
 uint32_t h=s.shape;
 LCRoom a={0,5+(int)(h%3),9+(int)(h>>4&3),7+(int)(h>>9&3),s.floor,7+(int)(h>>15&1),1};
 LCRoom b={17+(int)(h>>6&3),10+(int)(h>>17&3),7+(int)(h>>19&3),6+(int)(h>>22&3),s.floor,9+(int)(h>>28&3),0};
 LCRoom d={-14-(int)(h>>12&3),13+(int)(h>>24&3),5+(int)(h>>26&1),5+(int)(h>>20&3),s.floor-2,5,1};
 rooms[0]=a;rooms[1]=b;rooms[2]=d;
 tunnels[0]=(LCTunnel){0,0,a.x,a.z,a.floor,a.floor,2,4,1};
 tunnels[1]=(LCTunnel){a.x,a.z,8,8,a.floor,a.floor,2,4,0};
 tunnels[2]=(LCTunnel){8,8,b.x,b.z,a.floor,b.floor,2,5,0};
 tunnels[3]=(LCTunnel){a.x,a.z,-8,8,a.floor,a.floor-1,1,4,1};
 tunnels[4]=(LCTunnel){-8,8,d.x,d.z,a.floor-1,d.floor,2,4,1};
 tunnels[5]=(LCTunnel){d.x,d.z,b.x,b.z+5,d.floor,b.floor,1,4,1};
}
static inline void lc_add(LCColumn *c,int floor,int height,int open,int lush,int ground){
 int y=open?63:lc_min(floor+height,ground-2);
 if(!open&&y<floor+3)return;
 if(!c->open||floor<c->floor)c->floor=floor;
 c->ceiling=lc_max(c->ceiling,y);c->open=1;c->lush|=lush;
}
static inline LCColumn lc_column(LCSite s,int u,int v,int ground,const LCRoom rooms[3],const LCTunnel tunnels[6]){
 LCColumn c={0};
 if(v>=LC_MOUTH&&v<=2){
  int bend=v>-23&&v< -7&&(s.shape&1)==0;
  int wide=v> -26&&(v+37)%7<2?1:2;
  if(abs(u-bend)<=wide){
   int n=v-LC_MOUTH,fl=lc_max(s.floor,s.entry-n+n/9);
   lc_add(&c,fl,4,v<=LC_MOUTH+4||fl+4>=ground-1,1,ground);
  }
 }
 for(int i=0;i<3;i++){
  LCRoom r=rooms[i];
  double dx=(double)(u-r.x)/r.rx,dz=(double)(v-r.z)/r.rz,d=dx*dx+dz*dz;
  double fringe=(btr_hash(u,162+i*31,v,s.shape)%101/100.-.5)*.19;
  if(d<=1+fringe){
   int step=d>.78&&(u+v+i)%3!=0;
   lc_add(&c,r.floor+step,lc_max(3,r.height-(int)(4.4*d)),0,r.lush,ground);
  }
 }
 for(int i=0;i<6;i++){
  LCTunnel t=tunnels[i];
  double dx=t.u-t.x,dz=t.v-t.z,a=((u-t.x)*dx+(v-t.z)*dz)/(dx*dx+dz*dz);
  a=a<0?0:a>1?1:a;
  double p=t.x+a*dx,q=t.z+a*dz;
  if(hypot(u-p,v-q)<=t.width+.25)
   lc_add(&c,t.floor+(int)round(a*(t.end-t.floor)),t.height,0,t.lush,ground);
 }
 return c;
}
static inline int lc_ore(uint8_t b){return (b>=9&&b<=13)||b==29;}
static inline int lc_solid(uint8_t b){
 return (b>=1&&b<=15)||(b>=17&&b<=29)||b==31||b==32||b==46||b==47||b==50||b==51||
  b==54||(b>=56&&b<=58)||(b>=60&&b<=66)||(b>=68&&b<=72)||(b>=80&&b<=126&&(b-80)%8<=6);
}
typedef struct {uint16_t i;uint8_t block;} LCOre;
static inline void lc_put(uint8_t *block,int i,uint8_t id,LCOre *lost,int *n){
 uint8_t old=block[i];
 if(lc_ore(old)&&old!=id)lost[(*n)++]=(LCOre){(uint16_t)i,old};
 block[i]=id;
}
static inline void lc_restore(uint8_t *block,const LCOre *lost,int n){
 static const BTPos dirs[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
 for(int j=0;j<n;j++){
  const LCOre e=lost[j];
  int best=-1,distance=1<<20,ex=e.i%16,ez=e.i/16%16,ey=e.i/256;
  for(int y=lc_max(2,ey-2);y<=lc_min(62,ey+2);y++){
   if(e.block==12&&y>=16)continue;
   for(int z=0;z<16;z++)for(int x=0;x<16;x++){
    int i=btr_index(x,y,z);
    if(block[i]!=3&&block[i]!=65&&block[i]!=8)continue;
    int dx=x-ex,dz=z-ez,dy=y-ey,d=dx*dx+dz*dz+3*dy*dy;
    if(d>=distance)continue;
    for(int k=0;k<6;k++){
     BTPos p=dirs[k];int a=x+p.x,b=z+p.z;
     if((unsigned)a<16&&(unsigned)b<16&&!block[btr_index(a,y+p.y,b)]){
      best=i;distance=d;break;
     }
    }
   }
  }
  if(best>=0)block[best]=e.block;
 }
}
static inline void lc_carve_site(const LCWorld *w,int cx,int cz,LCSite s,uint8_t *block,LCOre *lost){
 LCRoom rooms[3];LCTunnel tunnels[6];lc_shape(s,rooms,tunnels);
 LCColumn columns[18][18]={{{0}}};
 for(int z=-1;z<=16;z++)for(int x=-1;x<=16;x++){
  int a=cx*16+x,b=cz*16+z;
  BTPos r=lc_rotate(a-s.x,b-s.z,(4-s.turn)%4);
  if(abs(r.x)<=LC_RADIUS&&abs(r.z)<=LC_RADIUS)
   columns[z+1][x+1]=lc_column(s,r.x,r.z,btr_height(w->seed,w->gen,a,b),rooms,tunnels);
 }
 static const BTPos dirs[]={{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}};
 int n=0;
 for(int z=0;z<16;z++)for(int x=0;x<16;x++){
  int a=cx*16+x,b=cz*16+z;
  LCColumn k=columns[z+1][x+1];uint32_t detail=btr_hash(a,349,b,s.shape);
  if(!k.open){
   if(detail%7>=4)continue;
   for(int d=0;d<4;d++){
    LCColumn q=columns[z+1+dirs[d].z][x+1+dirs[d].x];
    if(!q.open||!q.lush)continue;
    for(int y=q.floor+1;y<=lc_min(q.ceiling,q.floor+5);y++){
     int i=btr_index(x,y,z);
     if(block[i]==3&&btr_hash(a,y,b,s.shape)%5!=0)block[i]=65;
    }
   }
   continue;
  }
  for(int y=k.floor-2;y<=k.floor;y++){
   int i=btr_index(x,y,z);uint8_t old=block[i];
   if(y==k.floor&&k.lush&&detail%5!=0&&!lc_ore(old))lc_put(block,i,65,lost,&n);
   else if(!lc_solid(old)||(y==k.floor&&(old==5||old==17)))lc_put(block,i,3,lost,&n);
  }
  for(int y=k.floor+1;y<=k.ceiling;y++){
   int i=btr_index(x,y,z);uint8_t old=block[i];
   if(y>=k.floor+4&&k.ceiling<63&&lc_ore(old))continue;
   if(old)lc_put(block,i,0,lost,&n);
  }
  if(k.lush&&k.ceiling<63&&k.ceiling-k.floor>=5&&detail%5==0&&lc_solid(block[btr_index(x,k.ceiling+1,z)]))
   for(int y=k.ceiling;y>=lc_max(k.ceiling-2,k.floor+3);y--){
    int i=btr_index(x,y,z);if(!block[i])block[i]=67;
   }
 }
 lc_restore(block,lost,n);
}
/* Returns site count, or -1 on missing veto callback / allocation failure.
 * Listed disabled layouts are a no-op without a callback. Caller never
 * invokes overlay for a frozen chunk (those bytes bypass generation). */
static inline int lc_overlay(const LCWorld *w,int cx,int cz,uint8_t *block){
 if(w->caves_legacy||w->gen<LC_CURRENT_GEN)return 0;
 if(!w->protected_at)return -1;
 int x=cx*16,z=cz*16,n=0;
 LCOre *lost=NULL;
 for(int j=btr_div(z-LC_RADIUS,LC_CELL);j<=btr_div(z+15+LC_RADIUS,LC_CELL);j++)
 for(int i=btr_div(x-LC_RADIUS,LC_CELL);i<=btr_div(x+15+LC_RADIUS,LC_CELL);i++){
  LCSite s;
  if(lc_find(w,i,j,&s)&&s.x+LC_RADIUS>=x&&s.x-LC_RADIUS<x+16&&s.z+LC_RADIUS>=z&&s.z-LC_RADIUS<z+16){
   if(!lost){lost=malloc(16384*sizeof(*lost));if(!lost)return -1;}
   lc_carve_site(w,cx,cz,s,block,lost);n++;
  }
 }
 free(lost);return n;
}
#endif
