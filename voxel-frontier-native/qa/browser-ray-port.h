/* Authoritative Go Game.blockRay, written against the same voxel callback as
   browser-physics.h. d is normally unit length; t uses native ray units. */
#ifndef VF_BROWSER_RAY_PORT_H
#define VF_BROWSER_RAY_PORT_H
#include "browser-physics.h"
typedef struct {int x,y,z;} BRCell;
typedef struct {BRCell block,normal;int id;double t;} BRHit;
typedef struct {int step;double next,delta;} BRAxis;
static inline BRAxis br_axis(double d,double o,int i){
 if(d==0)return (BRAxis){0,INFINITY,INFINITY};
 return d>0?(BRAxis){1,(i+1-o)/d,1/d}:(BRAxis){-1,(i-o)/d,-1/d};
}
static inline int br_bounds(BPhVec o,BPhVec d,BPhVec lo,BPhVec hi,double max,double *t,BRCell *face){
 double a=0,b=max;
 int normal[3]={0};
 const double s[][4]={{o.x,d.x,lo.x,hi.x},{o.y,d.y,lo.y,hi.y},{o.z,d.z,lo.z,hi.z}};
 for(int i=0;i<3;i++){
  double q=s[i][0],v=s[i][1],l=s[i][2],h=s[i][3];
  if(fabs(v)<1e-9){if(q<l||q>h)return 0;continue;}
  double x=(l-q)/v,y=(h-q)/v;int sign=-1;
  if(x>y){double swap=x;x=y;y=swap;sign=1;}
  if(x>=a){a=x;normal[0]=normal[1]=normal[2]=0;normal[i]=sign;}
  if(y<b)b=y;
  if(a>b)return 0;
 }
 *t=a;
 if(face)*face=(BRCell){normal[0],normal[1],normal[2]};
 return 1;
}
static inline int br_shape(int id){return id>=80&&id<128&&(id-80)%8<7;}
static inline int br_shape_ray(BPhVec base,int state,BPhVec o,BPhVec d,double *best,BRCell *normal){
 BPhVec lo=bph_shift(base,0,state==1?.5:0,0),hi=bph_shift(base,1,state==1||state==2?1:.5,1);
 BRCell n={0};double t;
 int found=br_bounds(o,d,lo,hi,*best,&t,&n);
 if(found){*best=t;*normal=n;}
 if(state>=3){
  lo=bph_shift(base,state==3?.5:0,.5,state==5?.5:0);
  hi=bph_shift(base,state==4?.5:1,1,state==6?.5:1);
  if(br_bounds(o,d,lo,hi,*best,&t,&n)&&(!found||t<*best)){found=1;*best=t;*normal=n;}
 }
 return found;
}
static inline int br_vine(BPhWorld w,BRCell p,BPhVec o,BPhVec d,double *hit){
 static const int walls[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
 int found=0,mounted=0;
 for(int i=0;i<4;i++){
  int b=bph_block(w,p.x+walls[i][0],p.y,p.z+walls[i][1]);
  if(!((bph_solid(b)&&b!=31&&b!=32)||br_shape(b)))continue;
  BPhVec lo={p.x+(i==0?.012:i==1?.92:0),p.y,p.z+(i==2?.012:i==3?.92:0)};
  mounted=1;double t;
  if(br_bounds(o,d,lo,bph_shift(lo,i<2?.068:1,1,i<2?1:.068),*hit,&t,0)){*hit=t;found=1;}
 }
 if(!mounted){
  for(int i=0;i<2;i++){
   BPhVec lo={p.x+(i==0?.466:0),p.y,p.z+(i==1?.466:0)};double t;
   if(br_bounds(o,d,lo,bph_shift(lo,i==0?.068:1,1,i==1?.068:1),*hit,&t,0)){*hit=t;found=1;}
  }
 }
 return found;
}
static inline BRHit br_block_ray(BPhWorld w,BPhVec o,BPhVec d,double limit){
 BRCell p={(int)floor(o.x),(int)floor(o.y),(int)floor(o.z)},normal={0};
 BRAxis a=br_axis(d.x,o.x,p.x),b=br_axis(d.y,o.y,p.y),c=br_axis(d.z,o.z,p.z);
 double t=0;
 for(;t<=limit;){
  int id=bph_block(w,p.x,p.y,p.z);
  if(id&&!bph_water(id)){
   double hit=limit;BRCell n=normal;int found=0;
   BPhVec base={p.x,p.y,p.z};
   if(br_shape(id))found=br_shape_ray(base,(id-80)%8,o,d,&hit,&n);
   else if(id>=46&&id<=53){
    int s=(id-46)%4,along=s==0||s==3;
    found=br_bounds(o,d,bph_shift(base,along?0:.04,0,along?.04:0),
             bph_shift(base,along?1:.16,1,along?.16:1),limit,&hit,0);
   }else if(id==67)found=br_vine(w,p,o,d,&hit);
   else if(id==45||id==55){
    double margin=id==45?.34:.24,width=id==45?.32:.52,height=id==45?.74:.88;
    BPhVec lo=bph_shift(base,margin,0,margin);
    found=br_bounds(o,d,lo,bph_shift(lo,width,height,width),limit,&hit,0);
   }else{found=1;hit=t;}
   if(found)return (BRHit){p,n,id,hit};
  }
  if(a.next<=b.next&&a.next<=c.next){t=a.next;a.next+=a.delta;p.x+=a.step;normal=(BRCell){-a.step,0,0};}
  else if(b.next<=c.next){t=b.next;b.next+=b.delta;p.y+=b.step;normal=(BRCell){0,-b.step,0};}
  else{t=c.next;c.next+=c.delta;p.z+=c.step;normal=(BRCell){0,0,-c.step};}
 }
 return (BRHit){.t=limit};
}
#endif
