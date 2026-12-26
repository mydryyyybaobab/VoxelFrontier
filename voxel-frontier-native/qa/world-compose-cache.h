/* A bounded, owner-local cache. It holds no external files and does not
 * mutate the world. Call reset at open/close and bump epoch after migration. */
#ifndef VF_WORLD_COMPOSE_CACHE_H
#define VF_WORLD_COMPOSE_CACHE_H
#include "world-compose-browser.h"
enum { BPC_BUCKETS=16,BPC_WAYS=4 };
typedef struct {
 int x,z,kind;
 uint32_t stamp;
 uint8_t blocks[16384];
} BPCCell;
typedef struct {
 const BPWorld *owner;
 uint64_t epoch;
 uint32_t clock;
 BPCCell bucket[BPC_BUCKETS][BPC_WAYS];
} BPCache;
static inline void bpc_reset(BPCache *c){
 c->owner=NULL;c->epoch=0;c->clock=0;
 for(int i=0;i<BPC_BUCKETS;i++)
  for(int j=0;j<BPC_WAYS;j++)c->bucket[i][j].kind=BP_OUTSIDE;
}
/* The result belongs to the cache and can be evicted by later reads.
   An edit overlay, if supplied, must be reflected in the caller's epoch. */
static inline const BPCCell *bpc_chunk(BPCache *c,BPWorld *world,uint64_t epoch,int x,int z){
 if(c->owner!=world||c->epoch!=epoch){bpc_reset(c);c->owner=world;c->epoch=epoch;}
 BPCCell *bucket=c->bucket[btr_hash(x,316,z,world->villages.seed)&(BPC_BUCKETS-1)],*victim=bucket;
 uint32_t now=++c->clock;
 for(int j=0;j<BPC_WAYS;j++){
  BPCCell *cell=bucket+j;
  if(cell->kind!=BP_OUTSIDE&&cell->x==x&&cell->z==z){cell->stamp=now;return cell;}
  if(cell->kind==BP_OUTSIDE||(victim->kind!=BP_OUTSIDE&&now-cell->stamp>now-victim->stamp))victim=cell;
 }
 int kind=bp_chunk(world,x,z,victim->blocks);
 if(kind!=BP_GENERATED&&kind!=BP_FROZEN){victim->kind=BP_OUTSIDE;return NULL;}
 victim->x=x;victim->z=z;victim->stamp=now;victim->kind=kind;return victim;
}
#endif
