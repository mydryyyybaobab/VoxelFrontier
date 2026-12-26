#include "legacy-survey-browser.h"
#include <inttypes.h>
#include <stdio.h>
typedef struct {int x,z;uint32_t veto,blocked,legacy;} LSFixture;
static unsigned ls_bit(LSFixture *f,int x,int z){
 x-=f->x;z-=f->z;
 if((unsigned)x>=3||(unsigned)z>=3)abort();
 return 1u<<(z*3+x);
}
static int ls_fixture_veto(void *ctx,int x,int z){
 LSFixture *f=ctx;return (f->veto&ls_bit(f,x,z))!=0;
}
static int ls_fixture_legacy(void *ctx,int x,int z){
 LSFixture *f=ctx;return (f->legacy&ls_bit(f,x,z))!=0;
}
static int ls_fixture_blocked(void *ctx,int x,int z){
 LSFixture *f=ctx;return (f->blocked&ls_bit(f,btr_div(x,LS_GRID),btr_div(z,LS_GRID)))!=0;
}
static uint64_t ls_hash(const uint8_t *p){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<16384;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
static int ls_eq(LSStation a,LSStation b){
 return a.x==b.x&&a.y==b.y&&a.z==b.z&&a.facing==b.facing;
}
static int ls_bool(char word[6]){
 if(!strcmp(word,"true"))return 1;
 if(!strcmp(word,"false"))return 0;
 abort();
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 char type;int cells=0,sites=0,overlays=0,changed=0,rotations=0;
 while(fscanf(f," %c",&type)==1){
  uint32_t seed;int gen,cx,cz;
  if(fscanf(f,"%" SCNu32 " %d %d %d",&seed,&gen,&cx,&cz)!=4)return 2;
  LSFixture q={0};LSWorld w={seed,gen,&q,ls_fixture_veto,ls_fixture_blocked,ls_fixture_legacy};
  if(type=='S'){
   char v[6],b[6],o[6],ok[6];LSStation origin,station,actual={0};
   if(fscanf(f," %5s %5s %5s %d %d %d %d %5s %d %d %d %d",
    v,b,o,&origin.x,&origin.y,&origin.z,&origin.facing,ok,&station.x,&station.y,&station.z,&station.facing)!=12)return 2;
   q=(LSFixture){cx,cz,(uint32_t)ls_bool(v),(uint32_t)ls_bool(b),0};
   if(ls_origin(seed,cx,cz,&actual)!=ls_bool(o)||!ls_eq(actual,origin)){
    fprintf(stderr,"origin seed %" PRIu32 ", gen %d, cell %d,%d\n",seed,gen,cx,cz);return 1;
   }
   actual=(LSStation){0};
   if(ls_station_at(&w,cx,cz,&actual)!=ls_bool(ok)||!ls_eq(actual,station)){
    fprintf(stderr,"station seed %" PRIu32 ", gen %d, cell %d,%d\n",seed,gen,cx,cz);return 1;
   }
   if(ls_bool(ok)){sites++;rotations|=1<<station.facing;}
   cells++;
  }else if(type=='B'){
   uint64_t before,after;
   q.x=btr_div(cx*16+8,LS_GRID)-1;q.z=btr_div(cz*16+8,LS_GRID)-1;
   if(fscanf(f," %" SCNx32 " %" SCNx32 " %" SCNx32 " %" SCNx64 " %" SCNx64,
      &q.veto,&q.blocked,&q.legacy,&before,&after)!=5)return 2;
   uint8_t block[16384];btr_base_chunk(seed,gen,cx,cz,block);btr_trees(seed,gen,1,cx,cz,block);
   uint64_t a=ls_hash(block);
   int used=ls_overlay(&w,cx,cz,block);
   uint64_t b=ls_hash(block);
   if(a!=before||b!=after||used<0){
    fprintf(stderr,"overlay seed %" PRIu32 ", gen %d, chunk %d,%d: %" PRIx64 "/%" PRIx64 " -> %" PRIx64 "/%" PRIx64 "\n",
     seed,gen,cx,cz,a,before,b,after);return 1;
   }
   changed+=b!=a;overlays++;
  }else return 2;
 }
 fclose(f);
 const LSWorld missing={42,LS_GEN,NULL,NULL,NULL,NULL};
 uint8_t zero[16384]={0};
 if(ls_overlay(&missing,0,0,zero)!=-1||cells<20000||sites<1000||changed<300||rotations!=15)return 1;
 printf("Exact Go survey: %d candidate cells (%d active), %d overlay chunks (%d changed), all four rotations.\n",cells,sites,overlays,changed);
}
