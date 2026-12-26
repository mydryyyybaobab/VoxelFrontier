#include "world-compose-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
enum {GEOVILLAGE=1,GEOOBS};
typedef struct {int x,z,y,kind,biome,valid;} Place;
#define VF_LANDMARK_SELECTORS_ONLY
#include "../new-landmarks.inc"
#include "../vf_bridge.h"
#include "../new-loot.inc"
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"r");assert(f);char kind;
 unsigned positions=0,chests=0;
 while(fscanf(f," %c",&kind)==1){
  unsigned seed;int x,y,z,expected;
  BPWorld w={.villages={.gen=14,.frozen=bp_unmarked,.cell_state=bp_default_village},.spruce_species=1,.woven_caves=1};
  if(kind=='P'){
   assert(fscanf(f,"%u%d%d%d",&seed,&x,&z,&expected)==4);w.villages.seed=seed;
   assert(nl_surface_landmark(&w,x,z).kind==expected);
   Place seen[3]={0};
   for(int i=0;i<3;i++){
    int k,a,b,c;assert(fscanf(f,"%d%d%d%d",&k,&a,&b,&c)==4);
    Place v=nl_nearest(&w,x+.25,z+.75,0,seen,i);
    if(v.kind!=k||v.x!=a||v.y!=b||v.z!=c){fprintf(stderr,"seed %u %d %d i%d got %d %d %d %d expect %d %d %d %d\n",seed,x,z,i,v.kind,v.x,v.y,v.z,k,a,b,c);return 1;}seen[i]=v;
    if(k)assert(nl_arrived(v,a+.5,b+13,c+.5)&&!nl_arrived(v,a+.5,b+13.01,c+.5));
   }
   positions++;
  }else{
   assert(kind=='C'&&fscanf(f,"%u%d%d%d%d",&seed,&x,&y,&z,&expected)==5);
   w.villages.seed=seed;
   assert(nl_chest(&w,x,y,z)==expected&&nl_chest(&w,x,y+1,z)==0);chests++;
   VFStack bag[27];nl_generated_chest(&w,x,y,z,bag);
   for(int i=0;i<27;i++){
    char id[48];int n,d;assert(fscanf(f,"%47s %d %d",id,&n,&d)==3);
    assert(!strcmp(bag[i].id,n?id:"")&&bag[i].count==n&&bag[i].durability==d);
   }
  }
 }
 fclose(f);printf("%u landmark/route positions, %u generated chests matched Go.\n",positions,chests);
}
