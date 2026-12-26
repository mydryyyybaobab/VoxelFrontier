#include "structure-camps-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct {int x,z; unsigned freeze,villages;} SCFixture;
static unsigned sc_fixture_bit(SCFixture *f,int x,int z){
 int i=btr_div(x,SC_CELL)-f->x,j=btr_div(z,SC_CELL)-f->z;
 if(i<0||i>=3||j<0||j>=3) abort();
 return 1u<<(j*3+i);
}
static int freeze(void *ctx,int x,int z){
 SCFixture *f=ctx;return !!(f->freeze&sc_fixture_bit(f,x,z));
}
static int villages(void *ctx,int x,int z){
 SCFixture *f=ctx;return !!(f->villages&sc_fixture_bit(f,x,z));
}
static uint64_t hash64(uint64_t h,const void *bytes,size_t n){
 const uint8_t *b=bytes;
 while(n--) h=(h^*b++)*UINT64_C(1099511628211);
 return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");
 if(!f)return 2;
 const uint64_t start=UINT64_C(14695981039346656037);
 uint8_t initial[16384];
 for(size_t i=0;i<sizeof initial;i++)initial[i]=(uint8_t)((i*31+i/71*7+101)%74);
 unsigned rows=0,changed=0,v0=0,v1=0,fr=0,vi=0,old=0,near=0,north=0,south=0;
 for(;;){
  uint32_t seed;int gen,cx,cz,expected_count;unsigned fr_mask,vi_mask;char expects[6];
  uint64_t positions,blocks;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %x %x %d %5s %" SCNx64 " %" SCNx64,
               &seed,&gen,&cx,&cz,&fr_mask,&vi_mask,&expected_count,expects,&positions,&blocks);
  if(n==EOF)break;
  if(n!=10 || (strcmp(expects,"true") && strcmp(expects,"false")))return 2;
  int x=cx*SC_CS+8,z=cz*SC_CS+8;
  SCFixture fixture={btr_div(x,SC_CELL)-1,btr_div(z,SC_CELL)-1,fr_mask,vi_mask};
  SCCampWorld w={seed,gen,&fixture,freeze,villages};
  SCCamp camps[9];
  int count=sc_camps_around(w,x,z,camps);
  uint64_t sig=start;
  for(int i=0;i<count;i++){
   SCCamp c=camps[i];char str[96];
   int used=snprintf(str,sizeof str,"%d,%d,%d,%d;",c.x,c.y,c.z,c.variant);
   if(used<0||(unsigned)used>=sizeof str)return 2;
   sig=hash64(sig,str,(size_t)used);
   v1+=(c.variant==1);v0+=(c.variant==0);
  }
  int is_near=sc_camp_within(w,x,z,41);
  uint8_t data[sizeof initial];memcpy(data,initial,sizeof data);
  sc_build_camps(w,cx,cz,data);
  uint64_t bh=hash64(start,data,sizeof data);
  if(expected_count!=count||positions!=sig||blocks!=bh||is_near!=(expects[0]=='t')){
   fprintf(stderr,"mismatch seed %" PRIu32 " generation %d chunk %d,%d: camps %d/%d positions %016" PRIx64 "/%016" PRIx64 " blocks %016" PRIx64 "/%016" PRIx64 " near %d/%s\n",seed,gen,cx,cz,count,expected_count,sig,positions,bh,blocks,is_near,expects);
   fclose(f);return 1;
  }
  rows++;changed+=memcmp(data,initial,sizeof data)!=0;fr+=fr_mask!=0;vi+=vi_mask!=0;
  near+=is_near;old+=gen<7;north+=cz<0;south+=cz>0;
 }
 fclose(f);
 assert(rows>2000 && changed>400 && v0>0 && v1>0 && fr>0 && vi>0 && old>0 && near>0 && north>0 && south>0);
 printf("Exact Go camp overlay: %u chunks; %u altered, %u frozen-mask cases, %u village-mask cases, %u pre-camp-generation cases.\n",rows,changed,fr,vi,old);
 return 0;
}
