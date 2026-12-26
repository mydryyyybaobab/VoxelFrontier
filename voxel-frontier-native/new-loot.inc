/* Exact procedural chest contents from the Go backend. The math/rand
 * algorithm below is adapted from Go (Copyright 2009 The Go Authors);
 * see GO-MATH-RAND-LICENSE.txt. Not for security applications. */
#include "new-loot-rng-table.inc"
typedef struct {uint64_t arr[607];int tap,feed;} NLLootRng;
static inline int32_t nl_seedstep(int32_t x){
 int32_t v=48271*(x%44488)-3399*(x/44488);return v<0?v+INT32_MAX:v;
}
static inline void nl_rng_seed(NLLootRng *r,uint32_t seed){
 int32_t x=(int32_t)(seed%(uint32_t)INT32_MAX);if(!x)x=89482311;
 r->tap=0;r->feed=607-273;
 for(int i=-20;i<607;i++){
  x=nl_seedstep(x);
  if(i>=0){
   uint64_t u=(uint64_t)x<<40;x=nl_seedstep(x);u^=(uint64_t)x<<20;
   x=nl_seedstep(x);r->arr[i]=u^(uint64_t)x^(uint64_t)nl_rand_cooked[i];
  }
 }
}
static inline uint32_t nl_rng_int31(NLLootRng *r){
 if(--r->tap<0)r->tap+=607;
 if(--r->feed<0)r->feed+=607;
 uint64_t u=r->arr[r->feed]+r->arr[r->tap];
 r->arr[r->feed]=u;
 return (uint32_t)(u>>32)&INT32_MAX;
}
static inline unsigned nl_rng_intn(NLLootRng *r,unsigned n){
 uint32_t v=nl_rng_int31(r);
 if(!(n&(n-1)))return v&(n-1);
 uint32_t max=INT32_MAX-(UINT32_C(1)<<31)%n;
 while(v>max)v=nl_rng_int31(r);
 return v%n;
}
static inline void nl_rng_perm(NLLootRng *r,int *m,unsigned n){
 for(unsigned i=0;i<n;i++){
  unsigned j=nl_rng_intn(r,i+1);
  if(i!=j)m[i]=m[j];
  m[j]=(int)i;
 }
}
typedef struct {const char *id;unsigned lo,hi;int dur;} NLLoot;
static inline void nl_loot_add(NLLootRng *r,VFStack b[27],const int slots[27],int *used,NLLoot loot){
 VFStack *s=b+slots[(*used)++];
 snprintf(s->id,sizeof(s->id),"%s",loot.id);
 s->count=(int)(loot.lo+nl_rng_intn(r,loot.hi-loot.lo+1));s->durability=loot.dur;
}
static inline void nl_generated_chest(BPWorld *w,int x,int y,int z,VFStack out[27]){
 int type=nl_chest(w,x,y,z),slots[27],used=0;
 NLLootRng r;
 memset(out,0,27*sizeof(*out));nl_rng_seed(&r,btr_hash(x,y,z,w->villages.seed));nl_rng_perm(&r,slots,27);
 static const NLLoot station[]={{"copper_ingot",3,6,0},{"gold_ingot",1,2,0},{"stone_pick",1,1,130},{"torch",4,8,0},{"bandage",1,2,0}};
 static const NLLoot camp[]={{"bread",2,4,0},{"bandage",1,3,0},{"torch",3,7,0}};
 static const NLLoot pool[]={
  {"wheat_seeds",2,9,0},{"wheat",2,6,0},{"carrot",1,5,0},{"potato",1,5,0},
  {"apple",1,4,0},{"coal",1,6,0},{"planks",2,8,0},{"stick",2,6,0},
  {"copper_ingot",1,3,0},{"wool",1,3,0},{"cooked_meat",1,3,0},{"log",1,4,0},
  {"bread",1,4,0},{"torch",2,5,0},{"bandage",1,2,0}
 };
 if(type==GEOOBS){
  for(unsigned j=0;j<sizeof(station)/sizeof(*station);j++)nl_loot_add(&r,out,slots,&used,station[j]);
  return;
 }
 if(type==NL_CAMP)for(unsigned j=0;j<sizeof(camp)/sizeof(*camp);j++)nl_loot_add(&r,out,slots,&used,camp[j]);
 int order[15];nl_rng_perm(&r,order,type==NL_CAMP?12:15);
 unsigned n=4+nl_rng_intn(&r,4);
 for(unsigned i=0;i<n;i++)nl_loot_add(&r,out,slots,&used,pool[order[i]]);
 unsigned roll=nl_rng_intn(&r,100);
 if(roll<6)nl_loot_add(&r,out,slots,&used,(NLLoot){"diamond",1,2,0});
 else if(roll<18)nl_loot_add(&r,out,slots,&used,(NLLoot){"emerald",1,3,0});
 else if(roll<30)nl_loot_add(&r,out,slots,&used,(NLLoot){"gold_ingot",1,3,0});
 else if(roll<48)nl_loot_add(&r,out,slots,&used,(NLLoot){"iron_ingot",1,4,0});
 else if(roll<55)nl_loot_add(&r,out,slots,&used,(NLLoot){"stone_pick",1,1,130});
}
