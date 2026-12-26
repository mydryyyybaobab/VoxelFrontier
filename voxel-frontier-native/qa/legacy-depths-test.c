#include "legacy-depths-browser.h"
#include <inttypes.h>
#include <stdio.h>
static uint64_t ld_hash(const uint8_t *p){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<16384;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
static int ld_bool(char word[6]){
 if(!strcmp(word,"true"))return 1;
 if(!strcmp(word,"false"))return 0;
 abort();
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 char type;int valid=0,invalid=0,old=0,overlays=0,rot=0,hot=0;
 while(fscanf(f," %c",&type)==1){
  uint32_t seed;char legacy[6];
  if(fscanf(f,"%" SCNu32 " %5s",&seed,legacy)!=2)return 2;
  LDWorld w={seed,ld_bool(legacy)};
  if(type=='F'){
   LDFort f0,s=ld_fort(w);
   if(fscanf(f,"%d %d %d",&f0.dx,&f0.dz,&f0.turn)!=3)return 2;
   if(s.dx!=f0.dx||s.dz!=f0.dz||s.turn!=f0.turn)return 1;
   if(!w.legacy)rot|=1<<s.turn;
   BTPos p={4192,30,0},q=ld_local(s,ld_at(s,p));if(!btr_eq(p,q))return 1;
  }else if(type=='B'){
   char exists[6];int cx,cz;uint64_t base,full;
   if(fscanf(f,"%d %d %5s %" SCNx64 " %" SCNx64,&cx,&cz,exists,&base,&full)!=5)return 2;
   uint8_t block[16384];memset(block,255,sizeof(block));
   int yes=ld_bool(exists);
   if(ld_base(w,cx,cz,block)!=yes)return 1;
   if(!yes){
    invalid++;
    if(ld_chunk(w,cx,cz,block))return 1;
    for(int i=0;i<16384;i++)if(block[i]!=255)return 1;
    continue;
   }
   uint64_t a=ld_hash(block);
   if(memchr(block,LD_MELT,sizeof(block)))hot++;
   ld_structures(w,cx,cz,block);
   uint64_t b=ld_hash(block);
   if(a!=base||b!=full){
    fprintf(stderr,"seed %" PRIu32 ", old %d, chunk %d,%d: %" PRIx64 "/%" PRIx64 " -> %" PRIx64 "/%" PRIx64 "\n",
     seed,w.legacy,cx,cz,a,base,b,full);return 1;
   }
   valid++;old+=w.legacy;overlays+=a!=b;
  }else return 2;
 }
 fclose(f);
 if(valid<1000||old<400||invalid<150||overlays<120||hot<150||rot!=15)return 1;
 printf("Exact Go Depths: %d valid chunks (%d legacy) and %d invalid boundaries; %d structure chunks, %d melt-bearing chunks, all fortress turns.\n",
  valid,old,invalid,overlays,hot);
}
