/* Software first-person Canvas parity. Caller presents transparent sky
 * pixels over the scene sky, using nearest-neighbor scaling at display time. */
#ifndef VF_BROWSER_EYE_INC
#define VF_BROWSER_EYE_INC
#include <math.h>
#include <stdint.h>
#include "browser-tiles.h"
typedef struct {double x,y,z;} EyeVec;
typedef struct {double x,y,z,yaw,pitch,eye,bob;} EyeCamera;
typedef int (*EyeRead)(void *,int,int,int);
typedef struct {EyeRead read;void *ctx;} EyeWorld;
enum {EYE_PLAYER,EYE_VILLAGER,EYE_PIG,EYE_SHEEP,EYE_ZOMBIE,EYE_SKELETON,EYE_BLAZE,EYE_DROP};
typedef struct {EyeVec pos;int kind;} EyeActor;
typedef struct {
 int w,h;double aspect,day,fog[3],range,fov;
 int held_lantern,held_torch,target,tx,ty,tz,bobber,biting;
 EyeVec bobpos;
} EyeSettings;
typedef struct {double t,u,v;EyeVec pos;int id,axis,x,y,z;} EyeHit;
static inline double eye_clamp(double x,double a,double b){return fmax(a,fmin(b,x));}
static inline int eye_water(int id){return id==16||(id>=38&&id<=44);}
static inline double eye_surface(int id){return id==16?.94:(45-id)/9.;}
static inline int eye_read(EyeWorld w,int x,int y,int z){return y<0||y>=64?0:w.read(w.ctx,x,y,z);}
static inline int eye_wet(EyeWorld w,EyeVec p){
 int x=(int)floor(p.x),y=(int)floor(p.y),z=(int)floor(p.z),id=eye_read(w,x,y,z);
 return eye_water(id)&&(eye_water(eye_read(w,x,y+1,z))||p.y-y<eye_surface(id));
}
static inline int eye_boxes(int id,double q[2][6]){
 double *b=q[0];b[0]=b[1]=b[2]=0;b[3]=b[4]=b[5]=1;
 if(id>=80&&id<128&&(id-80)%8<=6){
  int s=(id-80)%8;
  if(s==1)b[1]=.5;
  if(s==0||s>=3)b[4]=.5;
  if(s>=3){
   double *r=q[1];r[0]=s==3?.5:0;r[1]=.5;r[2]=s==5?.5:0;
   r[3]=s==4?.5:1;r[4]=1;r[5]=s==6?.5:1;return 2;
  }
 }else if(id>=46&&id<=53){
  int s=(id-46)%4;
  if(s==0||s==3){b[2]=.04;b[5]=.04+.12;}else{b[0]=.04;b[3]=.04+.12;}
 }else if(eye_water(id))b[4]=eye_surface(id);
 else if(id==45){b[0]=b[2]=.43;b[3]=b[5]=.57;b[4]=.78;}
 else if(id==55){b[0]=b[2]=.24;b[3]=b[5]=.76;b[4]=.88;}
 else if(id==59)b[4]=.88;
 else if(id==67){b[0]=b[2]=.05;b[3]=b[5]=.95;}
 else if(id==30||(id>=33&&id<=37)){b[0]=b[2]=.13;b[3]=b[5]=.87;b[4]=id>=35?.34:.68;}
 else return 0;
 return 1;
}
static inline int eye_hit_box(EyeVec o,EyeVec d,const double *box,double *t,int *face){
 const double a[]={o.x,o.y,o.z},v[]={d.x,d.y,d.z};
 double lo=-INFINITY,hi=INFINITY;
 int axis=1;
 for(int i=0;i<3;i++){
  if(v[i]==0){if(a[i]<box[i]||a[i]>box[i+3])return 0;continue;}
  double x=(box[i]-a[i])/v[i],y=(box[i+3]-a[i])/v[i],enter=fmin(x,y);
  if(enter>lo){lo=enter;axis=i;}hi=fmin(hi,fmax(x,y));if(hi<lo)return 0;
 }
 if(hi<=.012||lo<=.012)return 0;
 *t=lo;*face=axis;return 1;
}
static inline EyeHit eye_trace(EyeWorld w,EyeVec o,EyeVec d,double range){
 int x=(int)floor(o.x),y=(int)floor(o.y),z=(int)floor(o.z);
 int sx=(d.x>0)-(d.x<0),sy=(d.y>0)-(d.y<0),sz=(d.z>0)-(d.z<0);
 double ix=sx?1/fabs(d.x):INFINITY,iy=sy?1/fabs(d.y):INFINITY,iz=sz?1/fabs(d.z):INFINITY;
 double tx=sx?(sx>0?x+1-o.x:o.x-x)*ix:INFINITY;
 double ty=sy?(sy>0?y+1-o.y:o.y-y)*iy:INFINITY;
 double tz=sz?(sz>0?z+1-o.z:o.z-z)*iz:INFINITY;
 double t=0;int axis=1;
 if(!(sx||sy||sz))return (EyeHit){0};
 for(int n=0;n<160&&t<=range;n++){
  if((y<0&&sy<=0)||(y>=64&&sy>=0))break;
  int id=eye_read(w,x,y,z);if(id<0)break;
  if(id>0){
   double best=INFINITY,boxes[2][6];int face=axis,k=eye_boxes(id,boxes);
   if(k){
    for(int i=0;i<k;i++){
     double p;int a;
     if(eye_hit_box((EyeVec){o.x-x,o.y-y,o.z-z},d,boxes[i],&p,&a)&&p<=range&&p<best){best=p;face=a;}
    }
   }else if(t>.012)best=t;
   if(isfinite(best)){
    EyeVec p={o.x+best*d.x,o.y+best*d.y,o.z+best*d.z};
    double u=face==0?p.z:p.x,v=face==1?p.z:-p.y;u-=floor(u);v-=floor(v);
    if(id!=28||u<.095||u>.905||v<.095||v>.905)return (EyeHit){best,u,v,p,id,face,x,y,z};
   }
  }
  if(tx<=ty&&tx<=tz){t=tx;tx+=ix;x+=sx;axis=0;}
  else if(ty<=tz){t=ty;ty+=iy;y+=sy;axis=1;}
  else{t=tz;tz+=iz;z+=sz;axis=2;}
 }
 return (EyeHit){0};
}
static inline int eye_layer(int id,int a){
 if(id>=80&&id<128&&(id-80)%8<=6){static const int base[]={3,7,69,70,71,72};id=base[(id-80)/8];}
 if(id==68)return a==1?59:58;
 if(id>=69&&id<=72)return id-9;
 if(eye_water(id))return 16;
 if(id==1)return a==1?1:20;
 if((id==4||id==20||id==22||id==24)&&a==1)return 21;
 if(id==15)return a==1?40:a==0?41:42;
 if(id==14&&a!=1)return a==0?14:8;
 if(id==54)return 45;
 if(id>=46&&id<=53)return id>=50?44:43;
 if(id>=56)return id-10>63?63:id-10;
 if(id>=20&&id<=37)return id+2;
 return id<20?id:7;
}
static inline void eye_view_size(int cw,int ch,int low,int *w,int *h){
 double aspect=(double)cw/ch;
 *h=(int)fmax(1,fmin(low?76:104,floor(208/aspect+.5)));
 *w=(int)fmax(1,floor(*h*aspect+.5));
}
static inline double eye_dot(EyeVec a,EyeVec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline EyeVec eye_project(EyeVec a,EyeVec r,EyeVec u,EyeVec f,int w,int h,double scale,double aspect){
 double t=eye_dot(a,f);
 return (EyeVec){w/2.+eye_dot(a,r)/t*w/2./(scale*aspect),h/2.-eye_dot(a,u)/t*h/2./scale,t};
}
static inline unsigned eye_byte(double x){return (unsigned)nearbyint(eye_clamp(x,0,255));}
static inline uint32_t eye_rgb(double r,double g,double b){return 0xff000000u|(eye_byte(r)<<16)|(eye_byte(g)<<8)|eye_byte(b);}
static inline void eye_stamp(uint32_t *rgba,float *depth,const EyeSettings *s,EyeVec a,EyeVec b,
                             double scale,double max,double rw,double rh,const int *color){
 if(b.z<.15||a.z<.15||a.z>max)return;
 double w=fmax(1,rw*s->h/(a.z*scale*2)),h=fmax(fmax(1,rh*s->h/(a.z*scale*2)),fabs(a.y-b.y)),top=fmin(a.y,b.y);
 for(int y=(int)eye_clamp(floor(top),0,s->h);y<(int)eye_clamp(ceil(top+h),0,s->h);y++)
 for(int x=(int)eye_clamp(floor(a.x-w*.5),0,s->w);x<(int)eye_clamp(ceil(a.x+w*.5),0,s->w);x++){
  int i=y*s->w+x;if(a.z>=depth[i]-.035)continue;depth[i]=(float)a.z;
  double shade=y-top<h*.29?1:.78;
  rgba[i]=eye_rgb(color[0]*shade,color[1]*shade,color[2]*shade);
 }
}
static inline void eye_draw(EyeWorld world,const EyeCamera *c,const EyeSettings *s,
                            const EyeActor *actors,int count,uint32_t *rgba,float *depth){
 double sy=sin(c->yaw),cy=cos(c->yaw),sp=sin(c->pitch),cp=cos(c->pitch);
 EyeVec r={cy,0,-sy},u={-sy*sp,cp,-cy*sp},f={sy*cp,sp,cy*cp};
 EyeVec o={c->x,c->y+(c->eye?c->eye:1.62)+c->bob,c->z};
 double scale=tan((s->fov?s->fov:75)*3.14159265358979323846/360),max=fmin(s->range,36);
 double flash=s->held_lantern?.65:s->held_torch?.48:0;
 struct {EyeVec p;int dist;} lamp[4];int lights=0;
 int ox=(int)floor(o.x),oy=(int)floor(o.y),oz=(int)floor(o.z);
 for(int z=-6;z<=6;z++)for(int x=-6;x<=6;x++)for(int y=-3;y<=3;y++){
  int id=eye_read(world,ox+x,oy+y,oz+z);if(id!=45&&id!=55)continue;
  int d=x*x+y*y+z*z,j=lights;while(j>0&&lamp[j-1].dist>d){if(j<4)lamp[j]=lamp[j-1];j--;}
  if(j<4){lamp[j].p=(EyeVec){ox+x+.5,oy+y+.55,oz+z+.5};lamp[j].dist=d;if(lights<4)lights++;}
 }
 int roof=0;for(int y=(int)ceil(o.y);y<64;y++){
  int id=eye_read(world,ox,y,oz);if(id>0&&!eye_water(id)){roof=1;break;}
 }
 const double face_light[]={.81,1,.69};
 for(int y=0,i=0;y<s->h;y++){
  double v=(1-2*(y+.5)/s->h)*scale;
  EyeVec row={f.x+v*u.x,f.y+v*u.y,f.z+v*u.z};
  for(int x=0;x<s->w;x++,i++){
   double a=(2*(x+.5)/s->w-1)*scale*s->aspect;
   EyeHit q=eye_trace(world,o,(EyeVec){row.x+a*r.x,row.y,row.z+a*r.z},max);
   if(!q.id){depth[i]=INFINITY;rgba[i]=0;continue;}
   depth[i]=(float)q.t;
   uint32_t tex=vf_tiles32[eye_layer(q.id,q.axis)*1024+(int)(q.v*32)*32+(int)(q.u*32)];
   double light=(roof?.49:.37+.63*s->day)*face_light[q.axis]+flash*fmax(0,1-q.t/10);
   for(int j=0;j<lights;j++){
    double dx=lamp[j].p.x-q.pos.x,dy=lamp[j].p.y-q.pos.y,dz=lamp[j].p.z-q.pos.z;
    light=fmax(light,.94-(dx*dx+dy*dy+dz*dz)*.033);
   }
   if(q.id==45||q.id==55||q.id==58||q.id==59)light=fmax(.92,light);
   double mf=roof?13:19,den=max-mf,mist=eye_clamp((q.t-mf)/(den?den:1),0,.72);
   int line=s->target&&s->tx==q.x&&s->ty==q.y&&s->tz==q.z&&(q.u>.976||q.u<.025||q.v>.976||q.v<.025);
   double colors[3];
   for(int j=0;j<3;j++)colors[j]=line?246:((tex>>(16-j*8))&255)*light*(1-mist)+(roof?24:s->fog[j]*255)*mist;
   rgba[i]=eye_rgb(colors[0],colors[1],colors[2]);
  }
 }
 static const int colors[][3]={{77,157,202},{197,147,86},{221,135,157},{228,226,210},{109,164,87},
                             {193,196,186},{239,164,58},{243,192,108}};
 for(int j=0;j<count;j++){
  int kind=actors[j].kind;
  if(kind<0||kind>EYE_DROP)kind=EYE_VILLAGER;
  EyeVec p={actors[j].pos.x-o.x,actors[j].pos.y-o.y,actors[j].pos.z-o.z};
  if(kind==EYE_DROP){
   p.y+=.13;p=eye_project(p,r,u,f,s->w,s->h,scale,s->aspect);
   eye_stamp(rgba,depth,s,p,p,scale,max,.22,.19,colors[kind]);continue;
  }
  int small=kind==EYE_PIG||kind==EYE_SHEEP;double size=small?.74:1.66;
  EyeVec a=eye_project((EyeVec){p.x,p.y+size,p.z},r,u,f,s->w,s->h,scale,s->aspect);
  EyeVec b=eye_project(p,r,u,f,s->w,s->h,scale,s->aspect);
  eye_stamp(rgba,depth,s,a,b,scale,max,small?.78:.49,size*.9,colors[kind]);
 }
 if(s->bobber){
  const int color[3]={s->biting?255:245,s->biting?239:81,s->biting?121:48};
  EyeVec p={s->bobpos.x-o.x,s->bobpos.y+.11-o.y,s->bobpos.z-o.z};
  p=eye_project(p,r,u,f,s->w,s->h,scale,s->aspect);
  eye_stamp(rgba,depth,s,p,p,scale,max,s->biting?.21:.13,.14,color);
 }
}
#endif
