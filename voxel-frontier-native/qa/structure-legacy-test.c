#include "structure-legacy-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static uint64_t sl_hash(const uint8_t *b,size_t n){
 uint64_t h=UINT64_C(14695981039346656037);
 while(n--)h=(h^*b++)*UINT64_C(1099511628211);
 return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");
 if(!f)return 2;
 uint8_t initial[SC_CS*SC_CS*SC_HEIGHT];
 for(size_t i=0;i<sizeof initial;i++)initial[i]=(uint8_t)((i*23+i/53*17+63)%74);
 unsigned rows=0,changed=0,migrated=0,coverage[14][8]={{0}};
 for(;;){
  uint32_t seed;int gen,layout,bio,x,y,z,cx,cz;uint64_t expected;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %d %d %d %d %d %" SCNx64,
               &seed,&gen,&layout,&bio,&x,&y,&z,&cx,&cz,&expected);
  if(n==EOF)break;
  if(n!=10||bio<1||bio>7||layout<4||layout>13)return 2;
  SVVillage v={x,y,z,bio,0,layout};
  SVWorld w={.seed=seed,.gen=gen};
  uint8_t blocks[sizeof initial];memcpy(blocks,initial,sizeof blocks);
  assert(!sl_visit_legacy_site(blocks,w,v,cx,cz));
  uint64_t got=sl_hash(blocks,sizeof blocks);
  if(got!=expected){
   fprintf(stderr,"mismatch seed %" PRIu32 ", gen %d, layout %d, biome %d, site %d,%d,%d, chunk %d,%d: %016" PRIx64 "/%016" PRIx64 "\n",
           seed,gen,layout,bio,x,y,z,cx,cz,got,expected);
   fclose(f);return 1;
  }
  rows++;changed+=memcmp(blocks,initial,sizeof blocks)!=0;migrated+=gen!=layout;coverage[layout][bio]++;
 }
 fclose(f);
 assert(rows>45000&&changed>25000&&migrated>15000);
 for(int layout=4;layout<=13;layout++)for(int bio=1;bio<=7;bio++)assert(coverage[layout][bio]>0);
 printf("Exact Go historical villages, generations 4–13: %u chunk fixtures (%u changed, %u at retained layouts after migration).\n",rows,changed,migrated);
 return 0;
}
