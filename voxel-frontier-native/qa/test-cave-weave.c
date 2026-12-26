#include "cave-weave-browser.h"
#include <inttypes.h>
#include <stdio.h>
typedef struct {int seed_side0,seed_depth0,wide,deep;unsigned flags;} BWMouthFixture;
static int fixture_protected(void *ctx,int x,int z){
 BWMouthFixture *p=ctx;
 x=btr_div(x,BW_CELL)-p->seed_side0;z=btr_div(z,BW_CELL)-p->seed_depth0;
 if(x<0||z<0||x>=p->wide||z>=p->deep)abort();
 return (int)((p->flags>>(z*p->wide+x))&1);
}
static uint64_t hash_bytes(uint64_t h,const uint8_t *p,int n){
 for(int i=0;i<n;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 int n=0,active=0,mouth=0;
 for(;;){
  uint32_t seed;int gen,cx,cz;unsigned flags;char carved[8];uint64_t before,columns,after;
  int result=fscanf(f,"%" SCNu32 " %d %d %d %x %7s %" SCNx64 " %" SCNx64 " %" SCNx64,
   &seed,&gen,&cx,&cz,&flags,carved,&before,&columns,&after);
  if(result==EOF)break;
  if(result!=9||(strcmp(carved,"true")&&strcmp(carved,"false"))){fclose(f);return 2;}
  int x0=cx*16,z0=cz*16;
  int a=btr_div(x0-30,BW_CELL),b=btr_div(z0-30,BW_CELL);
  BWMouthFixture p={a,b,btr_div(x0+45,BW_CELL)-a+1,btr_div(z0+45,BW_CELL)-b+1,flags};
  BWWorld w={seed,gen,fixture_protected,&p};
  uint8_t block[16384];BWColumn profile[256];
  int present=bw_columns(&w,cx,cz,profile),has_mouth=0;
  uint64_t col_hash=UINT64_C(14695981039346656037);
  for(int i=0;i<256;i++){
   BWColumn c=profile[i];
   uint8_t record[4]={0};if(c.active){
    record[0]=1;record[1]=(uint8_t)c.floor;record[2]=(uint8_t)c.ceiling;record[3]=(uint8_t)(c.rank+2);
    if(c.ceiling==63)has_mouth=1;
   }
   col_hash=hash_bytes(col_hash,record,4);
  }
  btr_base_chunk(seed,gen,cx,cz,block);btr_trees(seed,gen,1,cx,cz,block);
  uint64_t start=hash_bytes(UINT64_C(14695981039346656037),block,16384);
  int applied=bw_carve(&w,cx,cz,block);
  uint64_t end=hash_bytes(UINT64_C(14695981039346656037),block,16384);
  if(before!=start||after!=end||col_hash!=columns||present!=(carved[0]=='t')||applied!=present){
   fprintf(stderr,"mismatch seed %" PRIu32 " gen %d chunk %d,%d: before %" PRIx64 "/%" PRIx64 " columns %" PRIx64 "/%" PRIx64 " after %" PRIx64 "/%" PRIx64 "\n",
    seed,gen,cx,cz,start,before,col_hash,columns,end,after);fclose(f);return 1;
  }
  n++;active+=present;mouth+=has_mouth;
 }
 fclose(f);
 if(n<1000||active<700||mouth<5)return 1;
 BWWorld w={0};uint8_t untouch[16384]={0};
 if(bw_carve(&w,0,0,untouch)!=-1)return 1;
 printf("Exact Go woven stage: %d chunks, %d active cave chunks, %d skylight chunks; exclusion callback required.\n",n,active,mouth);
}
