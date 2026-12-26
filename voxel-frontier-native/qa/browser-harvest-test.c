#include "browser-harvest-port.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

enum {FIX_SIDE=15,FIX_COUNT=FIX_SIDE*FIX_SIDE*64,FIX_DROPS=512};
typedef struct {const char *id;int n;double x,y,z,vy;} ItemDrop;
typedef struct {
 int x,z,memo,count,strict;
 uint32_t rng;
 uint8_t b[FIX_COUNT],edited[FIX_COUNT],crop[FIX_COUNT];
 ItemDrop drop[FIX_DROPS];
} Fixture;
static int index_of(Fixture *f,BTPos p){
 int dx=p.x-f->x,dz=p.z-f->z;
 if((unsigned)dx>=FIX_SIDE||(unsigned)dz>=FIX_SIDE||(unsigned)p.y>=64)return -1;
 return (dz*FIX_SIDE+dx)*64+p.y;
}
static int original(void *ctx,BTPos p){
 Fixture *f=ctx;int i=index_of(f,p);
 return i<0?0:f->b[i];
}
static int edited(void *ctx,BTPos p){
 Fixture *f=ctx;int i=index_of(f,p);
 return i<0?0:f->edited[i];
}
static int raw(void *ctx,BTPos p,int b){
 Fixture *f=ctx;int i=index_of(f,p);
 if(i<0||p.y<1)return 0;
 f->b[i]=(uint8_t)b;f->edited[i]=1;return 1;
}
static void memo(void *ctx,BTPos p){
 Fixture *f=ctx;int i=index_of(f,p);assert(i>=0);
 if(f->crop[i]){f->crop[i]=0;f->memo--;}
}
static double rng(void *ctx){
 Fixture *f=ctx;
 f->rng^=f->rng<<13;f->rng^=f->rng>>17;f->rng^=f->rng<<5;
 return f->rng/4294967296.;
}
static void loot(void *ctx,BTPos p,const char *id,int n,int mode){
 Fixture *f=ctx;assert(f->count<FIX_DROPS);
 ItemDrop d={id,n,p.x+.5,p.y,p.z+.5,0};
 if(mode==BH_DROP_TOSSED){
  d.x=p.x+.25+.5*rng(f);d.y=p.y+.32;d.z=p.z+.25+.5*rng(f);d.vy=1.75;
 }
 if(!f->strict){
  int i=index_of(f,p);assert(i>=0&&f->b[i]==0&&f->edited[i]);
  assert(mode==BH_DROP_TOSSED&&n==1&&(!strcmp(id,"apple")||!strcmp(id,"stick")));
 }
 f->drop[f->count++]=d;
}
static uint64_t digest(Fixture *f){
 uint64_t r=UINT64_C(14695981039346656037);
 for(int i=0;i<FIX_COUNT;i++){
  r=(r^f->b[i])*UINT64_C(1099511628211);
  r=(r^f->edited[i])*UINT64_C(1099511628211);
 }
 return r;
}
int main(int argc,char **argv){
 assert(argc==2);
 FILE *file=fopen(argv[1],"r");assert(file);
 unsigned rows=0,cases=0,spawns=0,branches=0;
 char tag[3],name[64],spruce[6],strict[6],result[6],id[32];
 static Fixture f;
 while(fscanf(file,"%2s",tag)==1){
  memset(&f,0,sizeof f);f.rng=1234567;
  uint32_t seed;int gen,count;
  assert(!strcmp(tag,"F")&&fscanf(file,"%63s %"SCNu32" %d %5s %d %d %5s %d",
    name,&seed,&gen,spruce,&f.x,&f.z,strict,&count)==8);
  BHWorld w={seed,gen,!strcmp(spruce,"true"),&f,original,edited,raw,memo,loot,rng};
  f.strict=!strcmp(strict,"true");
  for(int i=0;i<FIX_SIDE*FIX_SIDE;i++)for(int y=0;y<64;){
   int run,b;
   assert(fscanf(file,"%d %d",&run,&b)==2&&run>=1&&run<=64-y&&b>=0&&b<256);
   memset(f.b+i*64+y,b,(size_t)run);y+=run;
  }
  for(int j=0;j<count;j++){
   BTPos p;int b,memos,drops;uint64_t hash;
   assert(fscanf(file,"%2s %d %d %d %d %5s %"SCNx64" %d %d",
    tag,&p.x,&p.y,&p.z,&b,result,&hash,&memos,&drops)==9&&!strcmp(tag,"A"));
   int old_count=f.count;
   int ok;
   if(b<0){
    int i=index_of(&f,p);assert(i>=0);if(!f.crop[i]){f.crop[i]=1;f.memo++;}ok=1;
   }else ok=bh_edit(w,p,b);
   uint64_t d=digest(&f);
   if(ok!=!strcmp(result,"true")||d!=hash||memos!=f.memo||(f.strict&&drops!=f.count-old_count)){
    fprintf(stderr,"%s action %d at %d,%d,%d write %d: status %d/%s hash %016"PRIx64"/%016"PRIx64" crop tracking %d/%d drops %d/%d\n",name,j,p.x,p.y,p.z,b,ok,result,d,hash,f.memo,memos,f.count-old_count,drops);
    return 1;
   }
   for(int i=0;i<drops;i++){
    int n;double x,y,z,v;
    assert(fscanf(file,"%2s %31s %d %lf %lf %lf %lf",tag,id,&n,&x,&y,&z,&v)==7&&!strcmp(tag,"D"));
    ItemDrop a=f.drop[old_count+i];
    assert(!strcmp(id,a.id)&&n==a.n&&fabs(a.x-x)<1e-12&&fabs(a.y-y)<1e-12&&fabs(a.z-z)<1e-12&&a.vy==v);
   }
   branches+=!f.strict&&f.count>old_count;
   spawns+=(unsigned)drops;rows++;
  }
  cases++;
 }
 fclose(file);
 assert(cases==12&&rows>=165&&spawns==12&&branches>=3);
 printf("Exact Go harvest terrain/editor effects: %u worlds, %u transitions, %u exact support drops; canopy loot placement uses identical per-leaf odds.\n",cases,rows,spawns);
}
