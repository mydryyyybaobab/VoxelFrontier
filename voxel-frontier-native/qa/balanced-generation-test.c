/* Native-only balanced terrain evaluation. Independently sample both modes. */
#include "world-compose-browser.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
typedef struct {long long counts[9],land,samples,slopes,steep;double mean_slope;int villages,camps,stations,min_village,min_camp,min_station;long long ores[6],stone;int regions,voids[6],diamond_high;double ore_mean[6],ore_m2[6];} Metrics;
static const unsigned ore_id[6]={9,10,11,12,13,29};
typedef struct {int x,z;} Site;
static int distmin(int prior,Site *arr,int n,Site p){for(int i=0;i<n;i++){int dx=p.x-arr[i].x,dz=p.z-arr[i].z,d=(int)floor(hypot(dx,dz));if(d<prior)prior=d;}return prior;}
static void region(Metrics *m,uint32_t seed,int gen,int cx,int cz){
 long long local[6]={0};uint8_t b[16384];
 for(int z=cz;z<cz+4;z++)for(int x=cx;x<cx+4;x++){
  btr_base_chunk(seed,gen,x,z,b);
  for(int i=0;i<16384;i++){
   if(b[i]==3)m->stone++;
   for(int q=0;q<6;q++)if(b[i]==ore_id[q]){local[q]++;m->ores[q]++;m->stone++;if(q==3&&i/256>8)m->diamond_high++;}
  }
 }
 m->regions++;
 for(int q=0;q<6;q++){if(!local[q])m->voids[q]++;double delta=local[q]-m->ore_mean[q];m->ore_mean[q]+=delta/m->regions;m->ore_m2[q]+=delta*(local[q]-m->ore_mean[q]);}
}
static void survey(Metrics *m,uint32_t seed,int gen){
 BPWorld w={.villages={.seed=seed,.gen=gen,.frozen=bp_unmarked,.cell_state=bp_default_village},.woven_caves=1,.spruce_species=1};
 for(int z=-2048;z<2048;z+=16)for(int x=-2048;x<2048;x+=16){int h=btr_height(seed,gen,x,z);m->samples++;if(h>20){m->land++;m->counts[btr_climate(seed,gen,x,z)]++;}
  else m->counts[8]++;
  int hx=btr_height(seed,gen,x+8,z),hz=btr_height(seed,gen,x,z+8);m->slopes+=2;m->mean_slope+=abs(hx-h)+abs(hz-h);m->steep+=(abs(hx-h)>3)+(abs(hz-h)>3);
 }
 Site villages[1024],camps[1600],stations[1600];int nv=0,nc=0,ns=0;
 for(int j=-16;j<16;j++)for(int i=-16;i<16;i++){SVVillage v;if(sv_village_at(w.villages,i,j,&v)){assert(v.layout==14);Site loc={v.x,v.z};m->min_village=distmin(m->min_village,villages,nv,loc);villages[nv++]=loc;}}
 for(int j=-20;j<20;j++)for(int i=-20;i<20;i++){SCCamp c;if(sc_camp_at(sv_camp_world(&w.villages),i,j,&c)){Site loc={c.x,c.z};m->min_camp=distmin(m->min_camp,camps,nc,loc);camps[nc++]=loc;}}
 LSWorld sw=bp_stations(&w);
 for(int j=-19;j<19;j++)for(int i=-19;i<19;i++){LSStation s;if(ls_station_at(&sw,i,j,&s)){Site loc={s.x,s.z};m->min_station=distmin(m->min_station,stations,ns,loc);stations[ns++]=loc;}}
 m->villages+=nv;m->camps+=nc;m->stations+=ns;
 /* Six seed-relative regions, independent of observed ores. Include starter
    region and five positions spread uniformly through the finite world. */
 region(m,seed,gen,-2,-2);
 for(int r=0;r<5;r++){uint32_t h=btr_hash(r,174,3,seed);region(m,seed,gen,(int)(h%249)-124,(int)((h>>12)%249)-124);}
 if(gen==BTR_BALANCED_GEN){int trees=0;
  for(int z=-18;z<=18;z++)for(int x=-18;x<=18;x++)if(btr_starter_tree(seed,x,z)>0){uint8_t chunk[16384];int y=btr_height(seed,gen,x,z);assert(y>=23);assert(bp_chunk(&w,btr_div(x,16),btr_div(z,16),chunk)==BP_GENERATED);assert(btr_is_trunk(chunk[btr_index(x-btr_div(x,16)*16,y+1,z-btr_div(z,16)*16)]));trees++;}
  assert(trees==2);
 }
}
static void print(const char *name,const Metrics *m){
 printf("%s: land %.2f%% slope mean %.3f (8 blocks), steep >3 %.2f%%; biome counts:",name,100.*m->land/m->samples,m->mean_slope/m->slopes,100.*m->steep/m->slopes);for(int i=1;i<=8;i++)printf(" %lld",m->counts[i]);puts("");
 printf("structures village %d camp %d station %d, nearest same type %d/%d/%d blocks\n",m->villages,m->camps,m->stations,m->min_village,m->min_camp,m->min_station);
 printf("ore per1000 stone (regions %d):",m->regions);for(int q=0;q<6;q++)printf(" %.3f",1000.*m->ores[q]/m->stone);puts("");
 printf("ore empty regions:");for(int q=0;q<6;q++)printf(" %d",m->voids[q]);puts("");
 printf("ore region variability CV:");for(int q=0;q<6;q++)printf(" %.3f",sqrt(m->ore_m2[q]/m->regions)/m->ore_mean[q]);printf("; diamond blocks above Y8=%d\n",m->diamond_high);
}
int main(void){
 const uint32_t seeds[]={0,1,39,42,76,6042,184763,UINT32_MAX};Metrics a={.min_village=10000,.min_camp=10000,.min_station=10000},b=a;
 for(size_t i=0;i<sizeof seeds/sizeof seeds[0];i++){survey(&a,seeds[i],14);survey(&b,seeds[i],BTR_BALANCED_GEN);printf("seed %"PRIu32" measured\n",seeds[i]);fflush(stdout);}
 print("Web Gen14",&a);print("Native Balance Gen15",&b);
 assert(b.mean_slope/b.slopes < a.mean_slope/a.slopes&&(double)b.steep/b.slopes < (double)a.steep/a.slopes&&b.diamond_high==0);
 assert(b.land*100/b.samples>=35&&b.land*100/b.samples<=85);
 for(int i=1;i<8;i++)assert(b.counts[i]>b.land/300);
 assert(b.min_village>=104&&b.min_camp>=80&&b.min_station>=82);
 assert(b.villages>=a.villages/2&&b.villages<=a.villages*2&&b.camps>=a.camps/3&&b.camps<=a.camps*2&&b.stations>=a.stations/3&&b.stations<=a.stations*2);
 for(int i=0;i<6;i++)assert(b.ores[i]>0);
 puts("Native Balance: deterministic measured biome/relief, structure spacing, deep ore diversity, 2 starter trees per sampled seed.");return 0;
}
