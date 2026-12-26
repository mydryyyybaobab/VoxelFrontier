#include "structure-crossroads-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static const uint64_t basis=UINT64_C(14695981039346656037);
static uint64_t sx_digest(uint64_t h,const void *bytes,size_t n){
 const uint8_t *a=bytes;
 while(n--)h=(h^*a++)*UINT64_C(1099511628211);
 return h;
}
static uint64_t sx_rect_hash(uint64_t h,SXRect a){
 char s[100];
 int n=snprintf(s,sizeof s,"%d,%d,%d,%d;",a.x1,a.z1,a.x2,a.z2);
 assert(n>0 && (unsigned)n<sizeof s);
 return sx_digest(h,s,(size_t)n);
}
static uint64_t sx_plan_hash(SVVillage v,const SXPlan *p){
 char s[100];
 int n=snprintf(s,sizeof s,"%d|",p->turn);
 uint64_t h=sx_digest(basis,s,(size_t)n);
 for(size_t i=0;i<p->house_count;i++){
  const SXHouse *a=p->houses+i;
  n=snprintf(s,sizeof s,"%d,%d,%d,%d,%d,%d,%d;",a->x,a->z,a->w,a->d,a->h,a->facing,a->kind);
  assert(n>0 && (unsigned)n<sizeof s);h=sx_digest(h,s,(size_t)n);
 }
 h=sx_digest(h,"|",1);
 for(size_t i=0;i<p->road_count;i++)h=sx_rect_hash(h,p->roads[i]);
 h=sx_digest(h,"|",1);
 for(size_t i=0;i<2;i++)h=sx_rect_hash(h,p->fields[i]);
 h=sx_digest(h,"|",1);
 BTPos d[SX_HOUSES+4];size_t count=sx_destinations(v,p,d);
 for(size_t i=0;i<count;i++){
  n=snprintf(s,sizeof s,"%d,%d,%d;",d[i].x,d[i].y,d[i].z);
  assert(n>0 && (unsigned)n<sizeof s);h=sx_digest(h,s,(size_t)n);
 }
 return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 uint8_t initial[SC_CS*SC_CS*SC_HEIGHT];
 for(size_t i=0;i<sizeof initial;i++)initial[i]=(uint8_t)((i*31+i/71*7+101)%74);
 unsigned rows=0,changed=0,covered[8][4]={{0}};
 for(;;){
  uint32_t seed;int bio,x,y,z,cx,cz;uint64_t expected_plan,expected_block;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %d %d %d %" SCNx64 " %" SCNx64,
               &seed,&bio,&x,&y,&z,&cx,&cz,&expected_plan,&expected_block);
  if(n==EOF)break;
  if(n!=9||bio<1||bio>8)return 2;
  SVVillage v={x,y,z,bio,0,SV_CROSSROAD_GEN};
  SVWorld w={.seed=seed,.gen=SV_CROSSROAD_GEN};
  SXPlan p=sx_plan(v);uint64_t ph=sx_plan_hash(v,&p);
  uint8_t blocks[sizeof initial];memcpy(blocks,initial,sizeof blocks);
  sx_land_and_roads(blocks,w,v,&p,cx,cz);
  uint64_t bh=sx_digest(basis,blocks,sizeof blocks);
  if(ph!=expected_plan||bh!=expected_block){
   fprintf(stderr,"mismatch seed %" PRIu32 ", biome %d, center %d,%d,%d, chunk %d,%d: plan %016" PRIx64 "/%016" PRIx64 " block %016" PRIx64 "/%016" PRIx64 "\n",
           seed,bio,x,y,z,cx,cz,ph,expected_plan,bh,expected_block);
   fclose(f);return 1;
  }
  rows++;changed+=memcmp(blocks,initial,sizeof blocks)!=0;covered[bio-1][p.turn]++;
 }
 fclose(f);
 assert(rows==2400 && changed>1500);
 for(int bio=0;bio<8;bio++)for(int t=0;t<4;t++)assert(covered[bio][t]==75);
 printf("Exact Go current-generation village plans and road overlay: %u chunks (%u changed), all 8 biome kits and 4 orientations.\n",rows,changed);
 return 0;
}
