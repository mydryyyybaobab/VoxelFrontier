#include "structure-villages-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
static unsigned cases;
static const SVVillage legacy_fixture[]={
 {-160,25,0,BTR_MEADOW,1,6},
 {159,24,-159,BTR_FOREST,1,5},
 {208,25,-160,BTR_SNOW,1,6},
 {-1029,26,773,BTR_CHERRY,1,5},
 {1534,23,-1538,BTR_DESERT,1,6}
};
typedef struct {uint32_t seed;int mode;} SVFixture;
static int frozen(void *ctx,int x,int z){
 SVFixture *f=ctx;
 return f->mode&&x>=-129&&x<=129&&z>=-129&&z<=129&&btr_hash(x,18,z,f->seed+773u)%163==0;
}
static SVCellState cell_state(void *ctx,int x,int z){
 SVFixture *f=ctx;SVCellState s={0};
 if(f->mode&&x>=-23&&x<=23&&z>=-23&&z<=23){
  uint32_t h=btr_hash(x,19,z,f->seed+773u);
  s.harbor_veto=h%5==0;
  if((h>>5)%4==0)s.preserved=12+(int)((h>>8)%2);
  for(unsigned i=0;i<5;i++)if((h>>(10+4*i))%9==0)s.legacy_layout|=1u<<(7+i);
 }
 return s;
}
typedef struct {uint64_t digest;int legacy;} SVDigest;
static void hash(SVDigest *d,const char *b){
 for(;*b;b++)d->digest=(d->digest^(uint8_t)*b)*UINT64_C(1099511628211);
}
static int visit(void *ctx,SVVillage v){
 SVDigest *d=ctx;char b[96];
 snprintf(b,sizeof b,"%d,%d,%d,%d,%s,%d;",v.x,v.y,v.z,v.biome,v.legacy?"true":"false",v.layout);
 hash(d,b);d->legacy+=v.legacy!=0;
 return 0;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 int ocean_sum=0,land_sum=0,legacy_sum=0,layout_sum=0,camp_sum=0;
 for(;;){
  uint32_t seed;int gen,mode,j,land,ocean,legacy,layout,camp;uint64_t expected;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %d %d %d %d %d %" SCNx64,
               &seed,&gen,&mode,&j,&land,&ocean,&legacy,&layout,&camp,&expected);
  if(n==EOF)break;
  if(n!=10)return 2;
  SVFixture fixture={seed,mode};
  SVWorld w={seed,gen,&fixture,frozen,cell_state,legacy_fixture,
   mode?sizeof legacy_fixture/sizeof legacy_fixture[0]:0};
  SCCampWorld cw=sv_camp_world(&w);
  SVDigest d={UINT64_C(14695981039346656037),0};
  int l=0,o=0,g=0,c=0;
  for(int i=-23;i<=23;i++){
   SVVillage v;
   if(sv_village_at(w,i,j,&v)){
    visit(&d,v);
    if(v.biome==BTR_COAST)o++;else l++;
    g+=v.layout!=gen;
   }else hash(&d,"-;");
   int x=i*sv_grid(gen)+(j%2)*19,z=j*sv_grid(gen)+(i%3)*27;
   sv_visit_villages(w,x,z,visit,&d);
   hash(&d,"|");SCCamp camps[9];int count=sc_camps_around(cw,x,z,camps);
   for(int k=0;k<count;k++){
    SCCamp p=camps[k];char b[96];
    snprintf(b,sizeof b,"%d,%d,%d,%d;",p.x,p.y,p.z,p.variant);hash(&d,b);
   }
   c+=count;hash(&d,"/");
  }
  if(expected!=d.digest||l!=land||o!=ocean||d.legacy!=legacy||g!=layout||c!=camp){
   fprintf(stderr,"mismatch seed %" PRIu32 " gen %d mode %d row %d: land %d/%d ocean %d/%d legacy %d/%d layout %d/%d camps %d/%d hash %016" PRIx64 "/%016" PRIx64 "\n",seed,gen,mode,j,l,land,o,ocean,d.legacy,legacy,g,layout,c,camp,d.digest,expected);
   fclose(f);return 1;
  }
  cases++;ocean_sum+=o;land_sum+=l;legacy_sum+=d.legacy;layout_sum+=g;camp_sum+=c;
 }
 fclose(f);
 assert(cases>=9000 && ocean_sum>100 && land_sum>1000 && legacy_sum>100 && layout_sum>100 && camp_sum>1000);
 printf("Exact Go village selection and composed camps: %u cells and neighborhoods, %d ocean sites, %d land sites, %d legacy visits, %d preserved layout sites, %d camp visits.\n",
        cases*47,ocean_sum,land_sum,legacy_sum,layout_sum,camp_sum);
 return 0;
}
