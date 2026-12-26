#include "../new-depths-runtime.inc"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
int main(int argc,char **argv){
 assert(argc==2);
 FILE *f=fopen(argv[1],"r");assert(f);
 uint32_t s;int l,n=0;
 while(fscanf(f,"%"SCNu32" %d",&s,&l)==2){
  LDWorld w={s,l};BTPos check[]={nd_checkpoint(w),nd_altar(w),nd_loot(w)};
  for(int i=0;i<3;i++){
   BTPos want;uint32_t seed;int legacy;
   if(i)assert(fscanf(f,"%"SCNu32" %d",&seed,&legacy)==2&&seed==s&&legacy==l);
   assert(fscanf(f,"%d %d %d",&want.x,&want.y,&want.z)==3&&nd_eq(want,check[i]));
  }
  for(int i=0;i<4;i++){
   NDVec a,b;double yaw;
   assert(fscanf(f,"%lf %lf %lf",&a.x,&a.y,&a.z)==3&&nd_spawn_candidate(w,i,0,&b,&yaw));
   assert(fabs(a.x-b.x)<1e-7&&fabs(a.y-b.y)<1e-7&&fabs(a.z-b.z)<1e-7);
  }
  n++;
 }
 assert(n==22);fclose(f);puts("Go/C Depths coordinate parity: 22 realm layouts, 154 landmarks and encounter anchors.");
}
