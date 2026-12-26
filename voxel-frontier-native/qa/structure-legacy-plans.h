/* Go village_layout.go, square.go and village_quarters.go historical plans.
 * All town coordinates are relative to v, in the already rotated frame
 * unless a field (which follows the original implementation's local frame). */
#ifndef STRUCTURE_LEGACY_PLANS_H
#define STRUCTURE_LEGACY_PLANS_H
#include "structure-crossroads-browser.h"

static inline void sl_add_road(SXPlan *p,SXRect a,int facing){
 p->roads[p->road_count++]=sx_turned(a,facing);
}
static inline void sl_add_house(SXPlan *p,int x,int z,int w,int d,int h,int facing,int kind){
 p->houses[p->house_count++]=(SXHouse){x,z,w,d,h,facing,kind};
}
static inline void sl_basic_square_roads(SXPlan *p,int wide){
 sl_add_road(p,(SXRect){-wide,-wide,wide,wide},0);
 sl_add_road(p,(SXRect){-24,-1,24,1},0);
 sl_add_road(p,(SXRect){-1,-24,1,24},0);
}
static inline SXPlan sl_quarter_plan(uint32_t key){
 SXPlan p={.turn=(int)((key>>8)&3)};
 static const int kinds[8]={SX_COTTAGE,SX_SMITH,SX_INN,SX_BAKERY,SX_BARN,SX_STORE,SX_COTTAGE,SX_HALL};
 sl_basic_square_roads(&p,6);
 for(int s=0;s<4;s++){
  int f=(s+p.turn)%4;
  sl_add_road(&p,(SXRect){-24,-24,24,-23},f);
  sl_add_road(&p,(SXRect){-12,-12,12,-10},f);
  for(int i=0;i<2;i++){
   int lane=i?8:-8,k=kinds[(s*2+i+(int)(key%8))%8],w=3,d=3,h=3;
   if(k==SX_INN||k==SX_BARN){w=d=h=4;}
   else if(k==SX_HALL){w=d=4;h=5;}
   else if(k==SX_SMITH||k==SX_BAKERY){w=d=4;}
   int x=lane,z=-18;sx_rotate(&x,&z,f);
   sl_add_house(&p,x,z,w,d,h,f,k);
   sl_add_road(&p,(SXRect){lane-1,-18+d+1,lane+1,-10},f);
  }
 }
 p.fields[0]=(SXRect){-21,-21,-14,-13};
 p.fields[1]=(SXRect){14,13,21,21};
 for(int i=0;i<2;i++){
  SXRect a=p.fields[i];
  int x=(a.x1+a.x2)/2,z=a.z1<0?a.z1-1:a.z2+1,edge=z>0?24:-24;
  sl_add_road(&p,(SXRect){x-1,sx_min(z,edge),x+1,sx_max(z,edge)},p.turn);
 }
 return p;
}
static inline SXPlan sl_square_plan(uint32_t key){
 SXPlan p={.turn=(int)((key>>8)&3)};
 static const int kinds[8]={SX_INN,SX_COTTAGE,SX_SMITH,SX_BARN,SX_COTTAGE,SX_BAKERY,SX_HALL,SX_STORE};
 sl_basic_square_roads(&p,5);
 for(int s=0;s<4;s++){
  int f=(s+p.turn)%4;
  sl_add_road(&p,(SXRect){-24,-24,24,-23},f);
  sl_add_road(&p,(SXRect){-12,-12,12,-10},f);
  sl_add_road(&p,(SXRect){-8,-15,-6,-5},f);
  sl_add_road(&p,(SXRect){6,-15,8,-5},f);
  for(int i=0;i<2;i++){
   int x=i?7:-7,z=-18,k=kinds[(s*2+i+(int)(key%3))%8];
   int w=k==SX_HALL||k==SX_INN||k==SX_BARN?4:3;
   sx_rotate(&x,&z,f);sl_add_house(&p,x,z,w,w,w,f,k);
  }
 }
 p.fields[0]=(SXRect){-20,-21,-14,-13};
 p.fields[1]=(SXRect){14,13,20,21};
 return p;
}
static inline SXPlan sl_old_square_plan(uint32_t key,int layout){
 SXPlan p={.turn=(int)((key>>8)&3)};
 static const SXHouse houses[4][6]={
  {{-13,-10,2,2,3,0,SX_COTTAGE},{13,-11,4,3,4,0,SX_INN},{-14,11,3,3,3,2,SX_SMITH},
   {12,11,2,3,3,2,SX_COTTAGE},{-22,0,3,2,3,3,SX_BAKERY},{22,0,3,4,4,1,SX_BARN}},
  {{-15,-10,3,3,3,0,SX_SMITH},{14,-10,4,3,4,0,SX_INN},{-15,12,3,4,4,2,SX_BARN},
   {13,9,2,2,3,2,SX_COTTAGE},{-7,-18,2,3,3,3,SX_COTTAGE},{8,-19,3,2,3,1,SX_BAKERY}},
  {{-12,-10,2,3,3,0,SX_COTTAGE},{14,-11,3,4,4,0,SX_BARN},{-13,10,3,2,3,2,SX_BAKERY},
   {14,10,3,3,3,2,SX_SMITH},{0,-21,4,3,4,0,SX_INN},{0,20,2,2,3,2,SX_COTTAGE}},
  {{-14,-14,3,3,3,0,SX_COTTAGE},{14,-14,4,4,4,0,SX_INN},{-14,14,3,3,3,2,SX_SMITH},
   {14,14,3,3,3,2,SX_COTTAGE},{-15,0,3,3,3,3,SX_BAKERY},{15,0,4,4,4,1,SX_BARN}}
 };
 static const SXRect streets[4][4]={
  {{-19,-1,17,1},{-1,-16,1,16},{-8,-16,-2,-7},{2,7,8,16}},
  {{-16,-1,15,1},{-1,-19,1,16},{-8,7,-2,16},{2,7,8,14}},
  {{-14,-1,15,1},{-1,-17,1,17},{-8,-14,-2,-7},{2,7,8,14}},
  {{-20,-1,20,1},{-1,-20,1,20},{-8,-18,-2,-8},{2,8,8,18}}
 };
 int m=(int)(key%3),row=layout>=10?3:m;
 memcpy(p.houses,houses[row],sizeof houses[row]);p.house_count=6;
 if(layout>=10){
  if(m==1){p.houses[0].kind=SX_SMITH;p.houses[2].kind=SX_COTTAGE;}
  if(m==2){p.houses[3].kind=SX_BAKERY;p.houses[4].kind=SX_COTTAGE;}
 }
 p.fields[0]=streets[row][2];p.fields[1]=streets[row][3];
 sl_add_road(&p,streets[row][0],p.turn);
 sl_add_road(&p,streets[row][1],p.turn);
 sl_add_road(&p,(SXRect){-5,-5,5,5},0);
 if(layout>=10)for(int side=-1;side<=1;side+=2){
  sl_add_road(&p,(SXRect){-21,side*6-1,21,side*6+1},p.turn);
  sl_add_road(&p,(SXRect){side*21,-21,side*21,21},p.turn);
  sl_add_road(&p,(SXRect){-21,side*21,21,side*21},p.turn);
 }
 for(size_t i=0;i<p.house_count;i++){
  SXHouse *h=&p.houses[i];sx_rotate(&h->x,&h->z,p.turn);
  h->facing=(h->facing+p.turn)%4;
  int x=0,z=h->d+1;sx_rotate(&x,&z,h->facing);x+=h->x;z+=h->z;
  SXRect path=h->facing%2?(SXRect){sx_min(0,x),z,sx_max(0,x),z}:(SXRect){x,sx_min(0,z),x,sx_max(0,z)};
  sl_add_road(&p,path,0);
 }
 return p;
}
static inline SXPlan sl_plan(SVVillage v){
 uint32_t key=btr_hash(v.x,117,v.z,812);
 if(v.layout>=12)return sl_quarter_plan(key);
 if(v.layout>=11)return sl_square_plan(key);
 return sl_old_square_plan(key,v.layout);
}
static inline SXPlan sl_frontier7_plan(SVVillage v){
 static const SXHouse houses[2][6]={
  {{-13,-12,4,4,4,0,SX_COTTAGE},{12,-13,5,4,5,0,SX_INN},{-14,12,4,4,4,2,SX_COTTAGE},
   {13,12,5,4,4,2,SX_SMITH},{-23,0,3,4,4,3,SX_BAKERY},{23,0,3,5,4,1,SX_BARN}},
  {{-12,-14,3,4,4,0,SX_COTTAGE},{13,-11,5,4,5,0,SX_INN},{-13,12,5,4,4,2,SX_BARN},
   {14,14,4,4,4,2,SX_SMITH},{-23,0,3,4,4,3,SX_BAKERY},{22,0,3,4,4,1,SX_COTTAGE}}
 };
 SXPlan p={0};
 memcpy(p.houses,houses[btr_hash(v.x,117,v.z,812)%2],sizeof houses[0]);p.house_count=6;
 sl_add_road(&p,(SXRect){-27,-1,27,1},0);sl_add_road(&p,(SXRect){-1,-23,1,23},0);
 sl_add_road(&p,(SXRect){-4,-4,4,4},0);
 p.fields[0]=(SXRect){-6,7,-3,17};p.fields[1]=(SXRect){3,7,6,17};
 for(size_t i=0;i<p.house_count;i++){
  SXHouse h=p.houses[i];int x=0,z=h.d+2;
  sx_rotate(&x,&z,h.facing);x+=h.x;z+=h.z;
  SXRect road=h.facing%2?(SXRect){sx_min(x,0),z-1,sx_max(x,0),z+1}:(SXRect){x-1,sx_min(z,0),x+1,sx_max(z,0)};
  sl_add_road(&p,road,0);
 }
 return p;
}
#endif
