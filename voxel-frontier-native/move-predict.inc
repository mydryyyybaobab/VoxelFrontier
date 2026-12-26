/* Render-only movement prediction. Port of web/move-predict.js.
   Never use a predicted pose in outgoing network actions or persistence. */
typedef int (*VFReadMotionVoxel)(int x,int y,int z);
typedef struct {
 double x,y,z,vx,vy,vz;
 int ground,crouch;
} VFMovePose;
typedef struct {
 VFMovePose pose,anchor;
 uint64_t serial,ack;
 double since_ms,lag_ms,move_ms,food;
 int ready,was_moving,split,tools;
} VFMovePredictor;
static inline double mp_clamp(double x,double a,double b){return fmax(a,fmin(x,b));}
static inline double mp_dist(VFMovePose a,VFMovePose b){return hypot(hypot(a.x-b.x,a.y-b.y),a.z-b.z);}
static inline int mp_solid(int b){
 switch(b){
 case 1:case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:
 case 10:case 11:case 12:case 13:case 14:case 15:case 17:case 18:case 19:
 case 20:case 21:case 22:case 23:case 24:case 25:case 26:case 27:case 28:
 case 29:case 31:case 32:case 54:case 56:case 57:case 58:case 60:case 61:
 case 62:case 63:case 64:case 65:case 66:case 68:case 69:case 70:case 71:case 72:return 1;
 default:return b<0;
 }
}
static inline int mp_overlap(VFMovePose p,double h,double x,double y,double z,double w,double k,double d){
 return p.x+.29>x+.001&&p.x-.29<x+w-.001&&p.y+h>y+.001&&p.y<y+k-.001&&p.z+.29>z+.001&&p.z-.29<z+d-.001;
}
static inline int mp_box(VFReadMotionVoxel read,VFMovePose p,double h){
 for(int y=(int)floor(p.y+.001);y<=(int)floor(p.y+h-.001);y++)
 for(int z=(int)floor(p.z-.289);z<=(int)floor(p.z+.289);z++)
 for(int x=(int)floor(p.x-.289);x<=(int)floor(p.x+.289);x++){
  int b=read(x,y,z);if(mp_solid(b))return 1;
  if(b>=46&&b<=53){
   int a=(b-46)%4,along_x=a==0||a==3;
   if(mp_overlap(p,h,x+(along_x?0:.04),y,z+(along_x?.04:0),along_x?1:.12,1,along_x?.12:1))return 1;
  }
  if(b>=80&&b<128){
   int s=(b-80)%8;
   if(s==2&&mp_overlap(p,h,x,y,z,1,1,1))return 1;
   if(s==1&&mp_overlap(p,h,x,y+.5,z,1,.5,1))return 1;
   if((s==0||(s>=3&&s<=6))&&mp_overlap(p,h,x,y,z,1,.5,1))return 1;
   if(s>=3&&s<=6&&mp_overlap(p,h,x+(s==3?.5:0),y+.5,z+(s==5?.5:0),s<=4?.5:1,.5,s>=5?.5:1))return 1;
  }
 }
 return 0;
}
static inline VFMovePose mp_up(VFMovePose p,double y){p.y+=y;return p;}
static inline int mp_water(int b){return b==16||(b>=38&&b<=44);}
static inline int mp_wet(VFReadMotionVoxel read,VFMovePose p){
 int x=(int)floor(p.x),y=(int)floor(p.y),z=(int)floor(p.z),b=read(x,y,z);
 return mp_water(b)&&(mp_water(read(x,y+1,z))||p.y-y<(b==16?.94:(45-b)/9.));
}
static inline int mp_autojump(VFReadMotionVoxel read,VFMovePose p,double dx,double dz,double h){
 double speed=hypot(dx,dz);
 if(speed<.35||mp_box(read,mp_up(p,.55),h)||mp_box(read,mp_up(p,1.05),h))return 0;
 const double samples[]={.12,.24,.38};
 for(unsigned i=0;i<3;i++){
  VFMovePose q=p;q.x+=dx*samples[i]/speed;q.z+=dz*samples[i]/speed;
  if(mp_box(read,q,h))return mp_box(read,mp_up(q,.83),h)&&!mp_box(read,mp_up(q,1.05),h);
 }
 return 0;
}
static inline void mp_axis(VFReadMotionVoxel read,VFMovePose *p,int axis,double delta,double h){
 int n=(int)ceil(fabs(delta)/.18);
 for(int j=0;j<n;j++){
  VFMovePose q=*p;double d=delta/n;
  if(!axis)q.x+=d;else if(axis==1)q.y+=d;else q.z+=d;
  if(mp_box(read,q,h)){
   if(axis!=1&&p->ground&&!mp_box(read,mp_up(*p,.55),h)&&!mp_box(read,mp_up(q,.55),h))q.y+=.55;
   else{if(axis==1){if(delta<0)p->ground=1;p->vy=0;}return;}
  }
  *p=q;
 }
}
static inline VFMovePose mp_step(VFReadMotionVoxel read,VFMovePose p,VFInput i,double dt,double food){
 if(i.crouch||!p.crouch||!mp_box(read,p,1.8))p.crouch=i.crouch!=0;
 double h=p.crouch?1.5:1.8;
 int wet=mp_wet(read,mp_up(p,.65));
 double f=mp_clamp(i.forward,-1,1),s=mp_clamp(i.strafe,-1,1),angle=i.yaw;
 double n=fmax(1,hypot(f,s)),speed=wet?3:p.crouch?1.5:i.sprint&&f>0&&food>2?6.1:4.3;
 double dx=(sin(angle)*f+cos(angle)*s)*speed/n,dz=(cos(angle)*f-sin(angle)*s)*speed/n;
 if(wet&&p.crouch)p.vy=-2.5;
 if(i.jump){if(wet)p.vy=3.8;else if(p.ground)p.vy=7.5;}
 else if(i.auto_jump&&p.ground&&!wet&&!p.crouch&&mp_autojump(read,p,dx,dz,h))p.vy=7.5;
 double a=-expm1(-dt*(wet?9:p.ground?30:12)*.4);
 p.vx+=(dx-p.vx)*a;p.vz+=(dz-p.vz)*a;
 if(fabs(p.vx)<.01)p.vx=0;
 if(fabs(p.vz)<.01)p.vz=0;
 double mx=p.vx*dt,mz=p.vz*dt;
 if(p.crouch&&p.ground){
  VFMovePose q=mp_up(p,-.12),v=q;q.x+=mx;v.z+=mz;
  if(!mp_box(read,q,h))mx=0;
  if(!mp_box(read,v,h))mz=0;
 }
 mp_axis(read,&p,0,mx,h);mp_axis(read,&p,2,mz,h);
 p.vy=mp_wet(read,mp_up(p,.65))?mp_clamp(p.vy+5*dt,-2.5,4):fmax(-30,p.vy-20*dt);
 p.ground=0;mp_axis(read,&p,1,p.vy*dt,h);
 return p;
}
static inline VFMovePose mp_fresh(VFReadMotionVoxel read,VFMovePose a){
 if(a.ground<0)a.ground=mp_box(read,mp_up(a,-.06),a.crouch?1.5:1.8);
 return a;
}
static inline void mp_reconcile(VFMovePredictor *m,VFReadMotionVoxel read,VFMovePose anchor,uint64_t serial,
 uint64_t ack,int hard,int split,int tools,double received,double rtt,double food){
 if(!serial||serial==m->serial)return;
 if(!m->ready)m->lag_ms=120;
 if(hard||!m->ready||(split&&m->split&&ack<m->ack)||mp_dist(m->pose,anchor)>(split?(tools?10.5:6.5):3.4)){
  m->pose=mp_fresh(read,anchor);m->move_ms=-1e20;m->was_moving=0;
 }
 m->ready=1;m->anchor=anchor;m->serial=serial;m->ack=ack;
 m->since_ms=received;m->lag_ms=m->lag_ms*.7+mp_clamp(rtt,0,1800)*.3;
 m->split=split;m->tools=tools;m->food=food;
}
static inline VFMovePose mp_advance(VFMovePredictor *m,VFReadMotionVoxel read,VFInput i,double dt,double now){
 if(!m->ready)return m->anchor;
 int expired=now-m->since_ms>2100;
 if(expired)i=(VFInput){0};
 int active=i.forward||i.strafe||i.jump||i.crouch;
 double pace=i.sprint&&i.forward>0&&m->food>2?6.1:4.3;
 double lag=m->lag_ms;
 VFMovePose p=m->pose,base=m->anchor;
 double maxlead=m->split&&m->tools?mp_clamp(.42+lag*pace*.001,.65,pace*1.6):
   m->split?mp_clamp(.45+lag*.0043,.65,4.65):mp_clamp(.65+lag*.00135,.65,1.8);
 double h=p.crouch?1.5:1.8;
 if(!mp_box(read,p,h)){
  if(active){
   m->move_ms=now;
   double dx=base.x-p.x,dz=base.z-p.z,s=sin(i.yaw),c=cos(i.yaw);
   if(m->was_moving&&dx*(s*i.forward+c*i.strafe)+dz*(c*i.forward-s*i.strafe)>0){
    double alpha=-expm1(-9*dt);VFMovePose q=p;q.x+=dx*alpha;q.z+=dz*alpha;
    if(!mp_box(read,q,h))p=q;
   }
   VFMovePose q=mp_step(read,p,i,dt,m->food);
   double x=q.x-base.x,z=q.z-base.z,len=hypot(x,z),k=len>maxlead?maxlead/len:1;
   q.x=base.x+x*k;q.z=base.z+z*k;q.y=mp_clamp(q.y,base.y-1,base.y+1.35);
   if(!mp_box(read,q,q.crouch?1.5:1.8))p=q;
  }else{
   p.vx=p.vz=0;
   double brake=m->split&&m->tools?mp_clamp(lag*.75+60,100,1150):mp_clamp(lag*.45+55,80,440);
   if(expired||now-m->move_ms>brake){
    double a=-expm1(-(expired?12:9)*dt);VFMovePose q=p;
    q.x+=(base.x-p.x)*a;q.y+=(base.y-p.y)*a;q.z+=(base.z-p.z)*a;
    q.vx=q.vy=q.vz=0;q.crouch=base.crouch;
    double qh=q.crouch?1.5:1.8;
    if(mp_box(read,q,qh)||mp_dist(q,base)<.005)p=mp_fresh(read,base);
    else{q.ground=mp_box(read,mp_up(q,-.06),qh);p=q;}
   }
  }
 }else if(!mp_box(read,base,base.crouch?1.5:1.8)){
  p=mp_fresh(read,base);
 }
 m->pose=p;m->was_moving=active;return p;
}
