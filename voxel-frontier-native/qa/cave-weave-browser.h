/* Exact standalone cave_weave.go stage. Not enabled on existing worlds.
 * The caller MUST supply Go-equivalent frozen/structure mouth exclusion.
 * Terrain underneath is the exact Go surface stage from terrain-base-browser.h. */
#ifndef CAVE_WEAVE_BROWSER_H
#define CAVE_WEAVE_BROWSER_H
#include "terrain-base-browser.h"
#include <stdlib.h>
enum { BW_CELL=40,BW_SIDE=16,BW_HEIGHT=64,BW_SEA=20,BW_LIMIT=2048,
 BW_MOUTH=24,BW_ARC=51,BW_ROUTE=1+2*BW_ARC+BW_MOUTH };
typedef struct {int x,z,floor,radius,height,junction,mouth,skylight;} BWSample;
typedef struct {int floor,ceiling,rank,active;} BWColumn;
typedef int (*BWProtected)(void *ctx,int x,int z);
typedef struct {uint32_t seed;int gen;BWProtected protected_mouth;void *ctx;} BWWorld;
static inline int bw_min(int a,int b){return a<b?a:b;}
static inline int bw_max(int a,int b){return a>b?a:b;}
static inline int bw_terrain(const BWWorld *w,int x,int z){return btr_height(w->seed,w->gen,x,z);}
static inline BWSample bw_anchor(const BWWorld *w,int cx,int cz){
 uint32_t h=btr_hash(cx,611,cz,w->seed^0x563376f3u);
 return (BWSample){.x=cx*BW_CELL+15+(int)((h>>4)%11),.z=cz*BW_CELL+15+(int)((h>>12)%11),
  .floor=7+(int)((h>>24)%6),.radius=2+(int)((h>>18)%3),.height=4+(int)((h>>20)%3),.junction=1};
}
static inline uint32_t bw_link(const BWWorld *w,int cx,int cz,int axis){
 return btr_hash(cx,741+axis*137,cz,w->seed^0x94cfad13u);
}
static inline int bw_arc(const BWWorld *w,BWSample a,BWSample b,uint32_t h,int along_x,BWSample out[BW_ARC]){
 const double pi=3.14159265358979323846264338327950288;
 int span=along_x?b.x-a.x:b.z-a.z;
 if(span<=a.radius+b.radius||span>=BW_ARC)return 0;
 double bend=(int)((h>>7)%13)-6,roll=(int)((h>>16)%7)-3;
 int height=3+(int)((h>>25)&1u);
 for(int i=0;i<=span;i++){
  double t=(double)i/span,s=sin(t*pi);
  int x=a.x+(int)round(t*(b.x-a.x)),z=a.z+(int)round(t*(b.z-a.z));
  int curl=(int)round(s*bend+sin(t*pi*2)*((int)((h>>19)%3)-1));
  if(along_x)z+=curl;else x+=curl;
  double grade=fmax(0,fmin(1,(double)(i-a.radius)/(span-a.radius-b.radius)));
  int floor=bw_max(5,a.floor+(int)round(grade*(b.floor-a.floor)+sin(grade*pi)*roll));
  int r=((h>>11)&1u)&&i%13>=4?2:1;
  if(bw_terrain(w,x,z)<floor+height+3||x< -BW_LIMIT||x>=BW_LIMIT||z< -BW_LIMIT||z>=BW_LIMIT)return 0;
  out[i]=(BWSample){.x=x,.z=z,.floor=floor,.radius=r,.height=height};
 }
 return span+1;
}
static inline int bw_mouth(const BWWorld *w,BWSample a,uint32_t h,BWSample out[BW_MOUTH]){
 if(h%5||w->protected_mouth(w->ctx,a.x,a.z))return 0;
 const int length=BW_MOUTH,dirs[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
 for(int i=0;i<4;i++){
  const int *d=dirs[(i+(int)(h>>28))%4];
  int xc=btr_div(a.x,BW_CELL),zc=btr_div(a.z,BW_CELL),axis=d[1]!=0;
  int sx=xc+bw_min(d[0],0),sz=zc+bw_min(d[1],0);
  uint32_t hash=bw_link(w,sx,sz,axis);
  BWSample scratch[BW_ARC];
  if(hash%100<73&&bw_arc(w,bw_anchor(w,sx,sz),bw_anchor(w,sx+1-axis,sz+axis),hash,!axis,scratch))continue;
  int x=a.x+d[0]*(length+1),z=a.z+d[1]*(length+1);
  int entry=bw_terrain(w,x,z);
  if(entry<BW_SEA+3||entry-a.floor>length-a.radius||x< -BW_LIMIT+3||x>=BW_LIMIT-3||z< -BW_LIMIT+3||z>=BW_LIMIT-3)continue;
  int j;
  for(j=1;j<=length;j++){
   x=a.x+d[0]*j;z=a.z+d[1]*j;
   int ground=bw_terrain(w,x,z),floor=a.floor+(entry-a.floor)*bw_max(0,j-a.radius)/(length-a.radius);
   if(ground<BW_SEA+2||(j>=length-2&&abs(ground-entry)>2))break;
   out[j-1]=(BWSample){.x=x,.z=z,.floor=floor,.radius=1,.height=4,.mouth=1,.skylight=j>=length-3||ground-floor<=5};
  }
  if(j>length)return length;
 }
 return 0;
}
static inline int bw_route(const BWWorld *w,int cx,int cz,BWSample out[BW_ROUTE]){
 if(!w->protected_mouth)return -1;
 BWSample a=bw_anchor(w,cx,cz);int n=0;
 if(bw_terrain(w,a.x,a.z)>=a.floor+6)out[n++]=a;
 for(int axis=0;axis<2;axis++){
  uint32_t h=bw_link(w,cx,cz,axis);if(h%100>=73)continue;
  n+=bw_arc(w,a,bw_anchor(w,cx+1-axis,cz+axis),h,!axis,out+n);
 }
 if(n>1)n+=bw_mouth(w,a,btr_hash(cx,823,cz,w->seed),out+n);
 return n;
}
static inline int bw_columns(const BWWorld *w,int cx,int cz,BWColumn cols[BW_SIDE*BW_SIDE]){
 if(!w->protected_mouth||cx< -128||cx>=128||cz< -128||cz>=128)return -1;
 memset(cols,0,BW_SIDE*BW_SIDE*sizeof(*cols));
 int x0=cx*BW_SIDE,z0=cz*BW_SIDE,active=0;
 for(int zc=btr_div(z0-30,BW_CELL);zc<=btr_div(z0+BW_SIDE+29,BW_CELL);zc++)
  for(int xc=btr_div(x0-30,BW_CELL);xc<=btr_div(x0+BW_SIDE+29,BW_CELL);xc++){
   BWSample cells[BW_ROUTE];int n=bw_route(w,xc,zc,cells);
   for(int j=0;j<n;j++){
    const BWSample *s=&cells[j];
    if(s->x+s->radius<x0||s->x-s->radius>=x0+BW_SIDE||s->z+s->radius<z0||s->z-s->radius>=z0+BW_SIDE)continue;
    for(int z=bw_max(z0,s->z-s->radius);z<=bw_min(z0+BW_SIDE-1,s->z+s->radius);z++)
     for(int x=bw_max(x0,s->x-s->radius);x<=bw_min(x0+BW_SIDE-1,s->x+s->radius);x++){
      int dx=x-s->x,dz=z-s->z,d=dx*dx+dz*dz,r2=s->radius*s->radius;
      if(d>r2)continue;
      int ground=bw_terrain(w,x,z),y=bw_min(ground-3,s->floor+s->height);
      if(s->skylight&&ground>=BW_SEA+2)y=BW_HEIGHT-1;
      if(y<s->floor+3)continue;
      int rank=s->mouth&&d==0?-2:2*d;
      if(s->junction){rank=-1;y=bw_max(s->floor+3,y-d*3/r2);}
      BWColumn *p=&cols[(z-z0)*BW_SIDE+(x-x0)];
      if(!p->active||rank<p->rank||(rank==p->rank&&s->floor<p->floor))*p=(BWColumn){s->floor,y,rank,1};
      else if(rank==p->rank&&s->floor==p->floor)p->ceiling=bw_max(p->ceiling,y);
      active=1;
     }
   }
  }
 return active;
}
static inline int bw_ore(int b){return (b>=9&&b<=13)||b==29;}
static inline int bw_support(int b){
 /* Go solid[] on generated blocks, including later-provided shape blocks. */
 return (b>=1&&b<=15)||(b>=17&&b<=29)||b==31||b==32||b==46||b==47||b==50||
        b==51||b==54||(b>=56&&b<=66&&b!=59)||(b>=68&&b<=72)||(b>=80&&b<128&&(b-80)%8<7);
}
static inline int bw_carve(const BWWorld *w,int cx,int cz,uint8_t block[16384]){
 BWColumn cols[BW_SIDE*BW_SIDE];
 int any=bw_columns(w,cx,cz,cols);if(any<=0)return any;
 /* Save only source index and ID; traversal guarantees no more entries
    than blocks in the bounded chunk. */
 uint16_t lost_at[16384];
 uint8_t lost_block[16384];int n=0;
 for(int z=0;z<BW_SIDE;z++)for(int x=0;x<BW_SIDE;x++){
  BWColumn c=cols[z*BW_SIDE+x];if(!c.active)continue;
  for(int y=c.floor-1;y<=c.floor;y++){
   int i=btr_index(x,y,z),b=block[i];if(!bw_support(b)||btr_is_foliage(b))block[i]=3;
  }
  for(int y=c.floor+1;y<=c.ceiling;y++){
   int i=btr_index(x,y,z),b=block[i];
   if(bw_ore(b)){
    if(y>=c.floor+4&&c.ceiling<BW_HEIGHT-1)continue;
    lost_at[n]=(uint16_t)i;lost_block[n++]=(uint8_t)b;
   }
   block[i]=0;
  }
 }
 for(int j=0;j<n;j++){
  int at=lost_at[j],ex=at%16,ez=at/16%16,ey=at/256,b=lost_block[j],best=-1,br=1<<20;
  for(int y=bw_max(2,ey-2);y<=bw_min(BW_HEIGHT-2,ey+2);y++){
   if(b==12&&y>=16)continue;
   for(int z=bw_max(0,ez-4);z<=bw_min(BW_SIDE-1,ez+4);z++)
    for(int x=bw_max(0,ex-4);x<=bw_min(BW_SIDE-1,ex+4);x++){
     int i=btr_index(x,y,z);if(block[i]!=3)continue;
     int dx=x-ex,dz=z-ez,dy=y-ey,rank=dx*dx+dz*dz+3*dy*dy;
     if(rank<br){best=i;br=rank;}
    }
  }
  if(best>=0)block[best]=(uint8_t)b;
 }
 return any;
}
#endif
