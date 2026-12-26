#include "structure-crossroads-sites.h"
#include "structure-crossroads-ramps.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static uint64_t hash(const uint8_t *b,size_t n){
 uint64_t h=UINT64_C(14695981039346656037);
 while(n--)h=(h^*b++)*UINT64_C(1099511628211);
 return h;
}
static int empty_frozen(void *ctx,int x,int z){(void)ctx;(void)x;(void)z;return 0;}
static int empty_veto(void *ctx,int x,int z,int side){(void)ctx;(void)x;(void)z;(void)side;return 0;}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 uint8_t initial[SC_CS*SC_CS*SC_HEIGHT];
 for(size_t i=0;i<sizeof initial;i++)initial[i]=(uint8_t)((i*23+i/53*17+63)%74);
 unsigned rows=0,changed=0,bio_turn[8][4]={{0}},bio_turn_role[8][4][SX_STORE]={{{0}}};
 for(;;){
  uint32_t seed;int bio,x,y,z,cx,cz;uint64_t expected,expected_full;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %d %d %d %" SCNx64 " %" SCNx64,
               &seed,&bio,&x,&y,&z,&cx,&cz,&expected,&expected_full);
  if(n==EOF)break;
  if(n!=9||bio<1||bio>8)return 2;
  SVVillage v={x,y,z,bio,0,SV_CROSSROAD_GEN};
  SXPlan plan=sx_plan(v);
  uint8_t blocks[sizeof initial];memcpy(blocks,initial,sizeof blocks);
  ss_build_sites(blocks,v,&plan,cx,cz);
  uint64_t got=hash(blocks,sizeof blocks);
  if(got!=expected){
   fprintf(stderr,"mismatch biome %d, center %d,%d,%d, chunk %d,%d: blocks %016" PRIx64 "/%016" PRIx64 "\n",bio,x,y,z,cx,cz,got,expected);
   fclose(f);return 1;
  }
  rows++;changed+=memcmp(blocks,initial,sizeof blocks)!=0;bio_turn[bio-1][plan.turn]++;
  SRWorld rr={{.seed=seed,.gen=SV_CROSSROAD_GEN,.frozen=empty_frozen},NULL,empty_veto,NULL};
  memcpy(blocks,initial,sizeof blocks);
  sx_land_and_roads(blocks,rr.world,v,&plan,cx,cz);
  ss_build_sites(blocks,v,&plan,cx,cz);
  sr_build(blocks,rr,v,plan.turn,cx,cz);
  got=hash(blocks,sizeof blocks);
  if(got!=expected_full){
   fprintf(stderr,"full village mismatch seed %" PRIu32 ", biome %d, site %d,%d,%d, chunk %d,%d: %016" PRIx64 "/%016" PRIx64 "\n",
    seed,bio,x,y,z,cx,cz,got,expected_full);
   fclose(f);return 1;
  }
  for(size_t i=0;i<plan.house_count;i++){
   SXHouse h=plan.houses[i];bio_turn_role[bio-1][h.facing][h.kind-1]++;
  }
 }
 fclose(f);
 assert(rows>9000&&changed>5000);
 for(int bio=0;bio<8;bio++)for(int turn=0;turn<4;turn++){
  assert(bio_turn[bio][turn]>0);
  for(int role=0;role<SX_STORE;role++)assert(bio_turn_role[bio][turn][role]>0);
 }
 printf("Exact complete Go Crossroads village (including separately checked civic sites, gardens, houses): %u chunks (%u changed), all 8 kits, 7 roles, 4 facings.\n",rows,changed);
 return 0;
}
