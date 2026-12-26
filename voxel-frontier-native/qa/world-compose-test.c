#include "world-compose-browser.h"
#include <inttypes.h>
#include <stdio.h>
static uint64_t digest(const uint8_t *buf){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<16384;i++){h^=buf[i];h*=UINT64_C(1099511628211);}
 return h;
}
static int fixture_frozen(void *ctx,int x,int z){return btr_hash(x,766,z,*(uint32_t *)ctx)%1801==0;}
static int fixture_chunk(void *ctx,int x,int z,uint8_t out[16384]){
 (void)ctx;(void)x;(void)z;memset(out,0,16384);out[500]=8;return 1;
}
static int fixture_station_veto(void *ctx,int x,int z){return btr_hash(x,401,z,*(uint32_t *)ctx)%11==0;}
static int fixture_station_legacy(void *ctx,int x,int z){return btr_hash(x,287,z,*(uint32_t *)ctx)%5==0;}
static void fixture_edit(void *ctx,int x,int z,uint8_t out[16384]){
 (void)ctx;(void)x;(void)z;out[btr_index(3,63,5)]=28;out[btr_index(1,2,2)]=0;out[btr_index(11,30,9)]=45;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"r");if(!f)return 2;
 uint32_t seed;int mode,x,z,n=0,full=0,frozen=0,k;
 uint64_t want,final;char spruce[6];uint8_t out[16384];
 while((k=fscanf(f,"%"SCNu32" %d %5s %d %d %"SCNx64" %"SCNx64,&seed,&mode,spruce,&x,&z,&want,&final))==7){
  BPWorld w={.villages={.seed=seed,.gen=14,.ctx=&seed,.frozen=fixture_frozen,.cell_state=bp_default_village},
   .spruce_species=!strcmp(spruce,"true"),.woven_caves=mode==0,.caves_legacy=mode==2,.depths_legacy=mode==2,.skip_villages=1,.station_veto=fixture_station_veto,
   .station_legacy=fixture_station_legacy,.frozen_chunk=fixture_chunk,.edit_overlay=fixture_edit};
  int result=bp_chunk(&w,x,z,out);uint64_t got=digest(out);
  if(result!=((x<128&&fixture_frozen(&seed,x,z))?BP_FROZEN:BP_GENERATED)||got!=want){
   fprintf(stderr,"seed %"PRIu32" mode %d chunk (%d,%d): result %d expected %016"PRIx64" got %016"PRIx64"\n",
    seed,mode,x,z,result,want,got);return 1;
  }
  w.skip_villages=0;
  int composed=bp_chunk(&w,x,z,out);got=digest(out);
  if(composed!=result||got!=final){
   fprintf(stderr,"Full generation seed %"PRIu32" mode %d chunk (%d,%d): result %d expected %016"PRIx64" got %016"PRIx64"\n",
    seed,mode,x,z,composed,final,got);return 1;
  }
  frozen+=result==BP_FROZEN;full++;n++;
 }
 fclose(f);
 if(k!=EOF||n<1000||full<1000||frozen<80)return 2;
 printf("Exact composed bytes: %d compared, %d matching the full Go generator, %d frozen.\n",n,full,frozen);
 return 0;
}
