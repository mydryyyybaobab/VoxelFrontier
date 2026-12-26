#include "terrain-base-browser.h"
#include <assert.h>
#include <stdio.h>
#include <inttypes.h>
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
 int gen,cx,cz,n=0;uint32_t seed;uint64_t want;
 while(fscanf(f,"%" SCNu32 " %d %d %d %" SCNx64,&seed,&gen,&cx,&cz,&want)==5){
  uint8_t out[16384];btr_base_chunk(seed,gen,cx,cz,out);btr_trees(seed,gen,1,cx,cz,out);
  uint64_t h=UINT64_C(14695981039346656037);
  for(int i=0;i<16384;i++)h=(h^out[i])*UINT64_C(1099511628211);
  if(h!=want){fprintf(stderr,"base terrain mismatch seed=%" PRIu32 " gen=%d %d,%d: %016" PRIx64 " != %016" PRIx64 "\n",seed,gen,cx,cz,h,want);return 1;}
  n++;
 }
 fclose(f);assert(n==160);puts("160 original Go base terrain chunks match the C foundation byte for byte.");
}
