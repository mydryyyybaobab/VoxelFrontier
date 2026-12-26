#include "legacy-caves-browser.h"
#include "cave-weave-browser.h"
#include <inttypes.h>
#include <stdio.h>
typedef struct {uint32_t seed,mask;int x,z,width,depth;} LCFixture;
static int LCfixture_veto(void *ctx,int x,int z){
 const LCFixture *f=ctx;int i=btr_div(x,LC_CELL)-f->x,j=btr_div(z,LC_CELL)-f->z;
 if(i<0||i>=f->width||j<0||j>=f->depth)abort();
 for(int a=0;a<3;a++){
  uint32_t h=btr_hash(i+f->x,87+a*149,j+f->z,f->seed+733u);
  if(x==(i+f->x)*LC_CELL+48+(int)(h>>7&15)&&z==(j+f->z)*LC_CELL+48+(int)(h>>17&15)){
   /* Identical coordinates have identical protection for every attempt. */
   return (f->mask>>(3*(j*f->width+i)+a))&1;
  }
 }
 abort();
}
typedef struct {uint32_t mask;int x,z,width,depth;} LWFixture;
static int LWfixture_veto(void *ctx,int x,int z){
 const LWFixture *f=ctx;int i=btr_div(x,BW_CELL)-f->x,j=btr_div(z,BW_CELL)-f->z;
 if(i<0||i>=f->width||j<0||j>=f->depth)abort();
 return (f->mask>>(j*f->width+i))&1;
}
static uint64_t hash_bytes(const uint8_t *p){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<16384;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 int n=0,changed=0,both=0,no_op=0,protected_count=0;
 for(;;){
  uint32_t seed,mask,woven;int gen,cx,cz,layout;uint64_t base,before,after;
  int k=fscanf(f,"%" SCNu32 " %d %d %d %d %" SCNx32 " %" SCNx32 " %" SCNx64 " %" SCNx64 " %" SCNx64,
   &seed,&gen,&cx,&cz,&layout,&mask,&woven,&base,&before,&after);
  if(k==EOF)break;
  if(k!=10||layout<0||layout>3){fclose(f);return 2;}
  int x=btr_div(cx*16-LC_RADIUS,LC_CELL),z=btr_div(cz*16-LC_RADIUS,LC_CELL);
  LCFixture p={seed,mask,x,z,btr_div(cx*16+15+LC_RADIUS,LC_CELL)-x+1,btr_div(cz*16+15+LC_RADIUS,LC_CELL)-z+1};
  LCWorld w={seed,gen,layout==0,LCfixture_veto,&p};
  uint8_t block[16384];btr_base_chunk(seed,gen,cx,cz,block);btr_trees(seed,gen,1,cx,cz,block);
  uint64_t a=hash_bytes(block);
  if(layout==2){
   int xx=btr_div(cx*16-30,BW_CELL),zz=btr_div(cz*16-30,BW_CELL);
   LWFixture q={woven,xx,zz,btr_div(cx*16+45,BW_CELL)-xx+1,btr_div(cz*16+45,BW_CELL)-zz+1};
   BWWorld ww={seed,gen,LWfixture_veto,&q};
   if(bw_carve(&ww,cx,cz,block)<0)return 2;
  }
  uint64_t b=hash_bytes(block);
  if(lc_overlay(&w,cx,cz,block)<0)return 2;
  uint64_t c=hash_bytes(block);
  if(a!=base||b!=before||c!=after){
   fprintf(stderr,"seed %" PRIu32 " gen %d chunk %d,%d layout %d base %" PRIx64 "/%" PRIx64
    " before %" PRIx64 "/%" PRIx64 " after %" PRIx64 "/%" PRIx64 "\n",seed,gen,cx,cz,layout,a,base,b,before,c,after);
   fclose(f);return 1;
  }
  n++;changed+=b!=c;both+=(a!=b&&b!=c);no_op+=(layout==0||layout==3);protected_count+=mask!=0;
 }
 fclose(f);
 LCWorld unavailable={42,LC_CURRENT_GEN,0,NULL,NULL};uint8_t zero[16384]={0};
 if(lc_overlay(&unavailable,0,0,zero)!=-1||n<2000||changed<300||both<25||no_op<1000||protected_count<25)return 1;
 printf("Exact Go expanded stage: %d chunks, %d carved, %d composed with woven, %d disabled layouts, %d with vetoes.\n",
  n,changed,both,no_op,protected_count);
}
