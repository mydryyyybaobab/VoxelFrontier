/* Go-authoritative locomotion; caller owns input timing, survival and world events. */
#ifndef VF_BROWSER_PHYSICS_H
#define VF_BROWSER_PHYSICS_H
#include <math.h>
typedef struct {double x,y,z;} BPhVec;
typedef int (*BPhBlock)(void *,int,int,int);
typedef struct {BPhBlock read;void *ctx;} BPhWorld;
typedef struct {BPhVec pos,move,knock;double vy;int ground,crouch;} BPhPlayer;
typedef struct {double forward,strafe,yaw;int jump,crouch,sprint,auto_jump;} BPhInput;
typedef struct {double effort,fall_damage;int wet,sprint,submerged;} BPhResult;
static inline BPhVec bph_shift(BPhVec p,double x,double y,double z){
 return (BPhVec){p.x+x,p.y+y,p.z+z};
}
static inline int bph_block(BPhWorld w,int x,int y,int z){return w.read(w.ctx,x,y,z);}
static inline int bph_solid(int b){
 return (b>=1&&b<=15)||(b>=17&&b<=29)||b==31||b==32||b==54||
 (b>=56&&b<=58)||(b>=60&&b<=66)||(b>=68&&b<=72);
}
static inline int bph_overlap(BPhVec p,double r,double h,double x,double y,double z,double a,double b,double c){
 return p.x+r>x+.001&&p.x-r<a-.001&&p.y+h>y+.001&&p.y<b-.001&&p.z+r>z+.001&&p.z-r<c-.001;
}
static inline int bph_shape_overlap(BPhVec p,double r,double h,double x,double y,double z,double a,double b,double c){
 return p.x+r-.001>x&&p.x-r+.001<a&&p.y+h-.001>y&&p.y+.001<b&&p.z+r-.001>z&&p.z-r+.001<c;
}
static inline int bph_box(BPhWorld w,BPhVec p,double r,double h){
 for(int y=(int)floor(p.y+.001);y<=(int)floor(p.y+h-.001);y++)
 for(int z=(int)floor(p.z-r+.001);z<=(int)floor(p.z+r-.001);z++)
 for(int x=(int)floor(p.x-r+.001);x<=(int)floor(p.x+r-.001);x++){
  if(y<0)return 1;
  int b=bph_block(w,x,y,z);
  if(b>=46&&b<=53){
   int s=(b-46)%4,along=s==0||s==3;
   if(bph_overlap(p,r,h,x+(along?0:.04),y,z+(along?.04:0),x+(along?1:.16),y+1,z+(along?.16:1)))return 1;
  }else if(b>=80&&b<128&&(b-80)%8<7){
   int s=(b-80)%8;
   if(s==2&&bph_shape_overlap(p,r,h,x,y,z,x+1,y+1,z+1))return 1;
   if(s==1&&bph_shape_overlap(p,r,h,x,y+.5,z,x+1,y+1,z+1))return 1;
   if((s==0||s>=3)&&bph_shape_overlap(p,r,h,x,y,z,x+1,y+.5,z+1))return 1;
   if(s>=3&&bph_shape_overlap(p,r,h,x+(s==3?.5:0),y+.5,z+(s==5?.5:0),
      x+(s==4?.5:1),y+1,z+(s==6?.5:1)))return 1;
  }else if(bph_solid(b))return 1;
 }
 return 0;
}
static inline int bph_water(int b){return b==16||(b>=38&&b<=44);}
static inline int bph_wet(BPhWorld w,BPhVec p){
 int x=(int)floor(p.x),y=(int)floor(p.y),z=(int)floor(p.z),b=bph_block(w,x,y,z);
 return bph_water(b)&&(bph_water(bph_block(w,x,y+1,z))||p.y-y<(b==16?.94:(45-b)/9.));
}
static inline int bph_autojump(BPhWorld w,BPhVec p,double dx,double dz,double h){
 double n=hypot(dx,dz);
 if(n<.35||bph_box(w,bph_shift(p,0,.55,0),.29,h)||bph_box(w,bph_shift(p,0,1.05,0),.29,h))return 0;
 const double samples[]={.12,.24,.38};
 for(int i=0;i<3;i++){
  BPhVec q=bph_shift(p,dx*samples[i]/n,0,dz*samples[i]/n);
  if(bph_box(w,q,.29,h))return bph_box(w,bph_shift(q,0,.83,0),.29,h)&&!bph_box(w,bph_shift(q,0,1.05,0),.29,h);
 }
 return 0;
}
static inline void bph_climb(BPhWorld w,BPhVec *p,double r,double h,double dx,double dz){
 double n=hypot(dx,dz);if(n<.01)return;
 BPhVec probe=bph_shift(*p,dx/n*.38,0,dz/n*.38);
 if(!bph_box(w,probe,r,h))return;
 int wet=0;
 for(int y=(int)floor(p->y)-1;y<=(int)floor(p->y+.8);y++)
 for(int z=(int)floor(p->z-.7);z<=(int)floor(p->z+.7);z++)
 for(int x=(int)floor(p->x-.7);x<=(int)floor(p->x+.7);x++)wet|=bph_water(bph_block(w,x,y,z));
 if(!wet)return;
 for(int i=1;i<=19;i++){
  double lift=i*.1;BPhVec up=bph_shift(*p,0,lift,0),q=bph_shift(probe,0,lift,0);
  if(bph_box(w,up,r,h))return;
  if(!bph_box(w,q,r,h)&&bph_box(w,bph_shift(q,0,-.16,0),r,h)){p->y+=lift;return;}
 }
}
static inline void bph_axis(BPhWorld w,BPhPlayer *p,double r,double h,int axis,double d){
 int n=(int)ceil(fabs(d)/.18);
 for(int j=0;j<n;j++){
  BPhVec q=p->pos;double e=d/n;
  if(axis==0)q.x+=e;else if(axis==1)q.y+=e;else q.z+=e;
  if(bph_box(w,q,r,h)){
   if(axis!=1&&p->ground&&!bph_box(w,bph_shift(p->pos,0,.55,0),r,h)&&!bph_box(w,bph_shift(q,0,.55,0),r,h)){
    p->pos=bph_shift(q,0,.55,0);continue;
   }
   if(axis==1){if(d<0)p->ground=1;p->vy=0;}
   return;
  }
  p->pos=q;
 }
}
static inline void bph_move(BPhWorld w,BPhPlayer *p,double r,double h,double dx,double dz,double dt){
 bph_axis(w,p,r,h,0,dx*dt);bph_axis(w,p,r,h,2,dz*dt);
 p->vy=bph_wet(w,bph_shift(p->pos,0,.65,0))?fmax(-2.5,fmin(4,p->vy+5*dt)):fmax(-30,p->vy-20*dt);
 p->ground=0;bph_axis(w,p,r,h,1,p->vy*dt);
}
static inline BPhResult bph_step(BPhWorld w,BPhPlayer *p,BPhInput in,double food,double dt){
 if(in.crouch)p->crouch=1;
 else if(p->crouch&&!bph_box(w,p->pos,.29,1.8))p->crouch=0;
 double f=in.forward,s=in.strafe,n=fmax(1,hypot(f,s)),h=p->crouch?1.5:1.8;
 BPhResult r={0};
 r.sprint=!p->crouch&&in.sprint&&f>0&&food>2;
 r.wet=bph_wet(w,bph_shift(p->pos,0,.65,0));
 r.submerged=bph_wet(w,bph_shift(p->pos,0,p->crouch?1.27:1.62,0));
 double speed=r.wet?3:p->crouch?1.5:r.sprint?6.1:4.3;
 double dx=(sin(in.yaw)*f+cos(in.yaw)*s)*speed/n,dz=(cos(in.yaw)*f-sin(in.yaw)*s)*speed/n;
 if(r.wet&&p->crouch)p->vy=-2.5;
 if(in.jump){if(r.wet)p->vy=3.8;else if(p->ground)p->vy=7.5;}
 else if(in.auto_jump&&p->ground&&!p->crouch&&!r.wet&&p->vy<=.01&&bph_autojump(w,p->pos,dx,dz,h))p->vy=7.5;
 double blend=1-exp(-dt*(r.wet?9:p->ground?30:12)*.4);
 p->move.x+=(dx-p->move.x)*blend;p->move.z+=(dz-p->move.z)*blend;
 if(fabs(p->move.x)<.01)p->move.x=0;
 if(fabs(p->move.z)<.01)p->move.z=0;
 dx=p->move.x;dz=p->move.z;double fall=p->vy;
 if(in.jump)bph_climb(w,&p->pos,.29,h,dx,dz);
 if(p->crouch&&p->ground){
  if(!bph_box(w,bph_shift(p->pos,dx*dt,-.12,0),.29,h))dx=0;
  if(!bph_box(w,bph_shift(p->pos,0,-.12,dz*dt),.29,h))dz=0;
 }
 BPhVec before=p->pos;
 bph_move(w,p,.29,h,dx+p->knock.x,dz+p->knock.z,dt);
 if(hypot(f,s)>.01&&dt>0)r.effort=hypot(p->pos.x-before.x,p->pos.z-before.z)/(speed*dt);
 double decay=exp(-6*dt);p->knock.x*=decay;p->knock.y*=decay;p->knock.z*=decay;
 if(p->ground&&fall< -15)r.fall_damage=ceil((-fall-14)*.7);
 return r;
}
#endif
