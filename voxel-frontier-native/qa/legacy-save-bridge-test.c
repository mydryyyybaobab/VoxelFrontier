#include "legacy-save-bridge-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
static uint64_t h64(const uint8_t *p){
 uint64_t h=UINT64_C(14695981039346656037);
 for(size_t i=0;i<16384;i++)h=(h^p[i])*UINT64_C(1099511628211);
 return h;
}
static int boolean(char *s){if(!strcmp(s,"true"))return 1;assert(!strcmp(s,"false"));return 0;}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 const char *const cases[]={"marked","upgrade14","upgrade13","upgrade12","upgrade7"};
 int chunks=0,frozen=0,masks=0;
 for(size_t i=0;i<sizeof(cases)/sizeof(*cases);i++){
  char path[512];int n=snprintf(path,sizeof(path),"%s/%s.json",argv[1],cases[i]);
  assert(n>0&&(size_t)n<sizeof(path));FILE *f=fopen(path,"rb");assert(f);
  size_t cap=1024*1024;char *data=malloc(cap);assert(data);
  size_t len=fread(data,1,cap,f);assert(feof(f)&&!ferror(f));fclose(f);
  LGGame g={0};assert(lg_parse(data,len,&g));free(data);
  LBBridge b={0};assert(lb_build(&b,&g.world,&g));
  n=snprintf(path,sizeof(path),"%s/%s.txt",argv[1],cases[i]);
  assert(n>0&&(size_t)n<sizeof(path));f=fopen(path,"rb");assert(f);
  char type;
  while(fscanf(f," %c",&type)==1){
   char a[6],c[6],w[6],d[6],e[6];int x,z;
   if(type=='G'){
    uint32_t seed;int gen;
    assert(fscanf(f,"%" SCNu32 " %d %5s %5s %5s %5s",&seed,&gen,a,c,w,d)==6);
    assert(b.world.villages.seed==seed&&b.world.villages.gen==gen&&b.world.spruce_species==boolean(a)&&
      b.world.caves_legacy==boolean(c)&&b.world.woven_caves==boolean(w)&&b.world.depths_legacy==boolean(d));
   }else if(type=='M'){
    int preserve;unsigned versions;
    assert(fscanf(f,"%d %d %d %u %5s %5s %5s %5s %5s",&x,&z,&preserve,&versions,a,c,w,d,e)==9);
    SVCellState m=lb_village_state(&b,x,z);
    if(m.preserved!=preserve||m.legacy_layout!=versions||!!m.harbor_veto!=boolean(a)||
       !!lb_station_veto(&b,x,z)!=boolean(c)||!!lb_station_legacy(&b,x,z)!=boolean(w)||
       !!lb_ramp_veto(&b,x,z,0)!=boolean(d)||!!lb_ramp_veto(&b,x,z,1)!=boolean(e)){
     fprintf(stderr,"%s mask (%d,%d) mismatch: got %d %u %d %d %d %d %d expected %d %u %s %s %s %s %s\n",
      cases[i],x,z,m.preserved,m.legacy_layout,m.harbor_veto,!!lb_station_veto(&b,x,z),!!lb_station_legacy(&b,x,z),
      !!lb_ramp_veto(&b,x,z,0),!!lb_ramp_veto(&b,x,z,1),preserve,versions,a,c,w,d,e);return 1;
    }
    masks++;
   }else if(type=='C'){
    int kind;uint64_t hash;
    assert(fscanf(f,"%d %d %d %" SCNx64,&x,&z,&kind,&hash)==4);
    uint8_t bytes[16384];memset(bytes,255,sizeof(bytes));
    int actual=bp_chunk(&b.world,x,z,bytes);
    if(actual!=kind||(kind&&h64(bytes)!=hash)){
     fprintf(stderr,"%s chunk (%d,%d) kind %d/%d, bytes %016" PRIx64 "/%016" PRIx64 "\n",
      cases[i],x,z,actual,kind,h64(bytes),hash);return 1;
    }
    if(!kind)for(size_t j=0;j<sizeof(bytes);j++)assert(bytes[j]==255);
    chunks+=kind!=0;frozen+=kind==BP_FROZEN;
   }else assert(0);
  }
  fclose(f);
  lb_dispose(&b);lg_dispose(&g);
 }
 assert(chunks>1000&&frozen>10&&masks==5*45*45);
 printf("Snapshot bridge matches %d chunks (%d frozen) and %d saved/derived masks across five Go layouts.\n",chunks,frozen,masks);
}
