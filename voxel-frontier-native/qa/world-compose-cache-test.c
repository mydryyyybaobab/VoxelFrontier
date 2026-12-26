#include "world-compose-cache.h"
#include <assert.h>
#include <stdio.h>
static int value=45,generated;
static BPCache cache;
static void write_probe(void *ctx,int cx,int cz,uint8_t *buf){
 (void)ctx;(void)cx;(void)cz;buf[btr_index(0,50,0)]=(uint8_t)value;generated++;
}
int main(void){
 BPWorld w={.villages={.seed=184763,.gen=14,.frozen=bp_unmarked,.cell_state=bp_default_village},
  .spruce_species=1,.woven_caves=1,.edit_overlay=write_probe};
 const BPCCell *q=bpc_chunk(&cache,&w,1,0,0);
 assert(q&&generated==1&&q->blocks[btr_index(0,50,0)]==45);
 assert(bpc_chunk(&cache,&w,1,0,0)==q&&generated==1);
 value=28;q=bpc_chunk(&cache,&w,2,0,0);
 assert(q&&generated==2&&q->blocks[btr_index(0,50,0)]==28);
 BPWorld other=w;other.villages.seed=0;
 assert(bpc_chunk(&cache,&other,2,0,0)&&generated==3);
 assert(!bpc_chunk(&cache,&other,2,-129,0)&&generated==3);
 BTPos p[8];int n=0;
 for(int z=1;z<4&&n<8;z++)for(int x=-128;x<128&&n<8;x++)
  if(!(btr_hash(x,316,z,0)&(BPC_BUCKETS-1)))p[n++]=(BTPos){x,0,z};
 assert(n==8);
 for(int j=0;j<4;j++)assert(bpc_chunk(&cache,&other,2,p[j].x,p[j].z));
 assert(generated==7);
 assert(bpc_chunk(&cache,&other,2,p[0].x,p[0].z)&&generated==7);
 assert(bpc_chunk(&cache,&other,2,p[4].x,p[4].z)&&generated==8);
 assert(bpc_chunk(&cache,&other,2,p[0].x,p[0].z)&&generated==8);
 assert(bpc_chunk(&cache,&other,2,p[1].x,p[1].z)&&generated==9);
 bpc_reset(&cache);assert(bpc_chunk(&cache,&other,2,p[0].x,p[0].z)&&generated==10);
 puts("64-chunk cache: repeat reads, separate worlds/epochs, failed chunks and eviction passed.");
 return 0;
}
