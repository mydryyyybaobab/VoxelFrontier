#include "structure-crossroads-ramps.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
typedef struct{int mode,side,fx,fz;} SRFixture;
static int frozen(void *ctx,int x,int z){
 SRFixture *f=ctx;return f->mode==2&&x==f->fx&&z==f->fz;
}
static int veto(void *ctx,int x,int z,int side){
 (void)x;(void)z;SRFixture *f=ctx;return f->mode==1&&side==f->side;
}
typedef struct {int x,z,side,n;} SRMark;
static int remembered(void *ctx,int x,int z,int side){
 SRMark *m=ctx;return m->n&&m->x==x&&m->z==z&&m->side==side;
}
static void remember(void *ctx,int x,int z,int side){
 SRMark *m=ctx;m->x=x;m->z=z;m->side=side;m->n++;
}
static SVCellState empty_cell(void *ctx,int x,int z){
 (void)ctx;(void)x;(void)z;return (SVCellState){0};
}
static void check_ramp_occupancy(void){
 /* Go TestDryV14RoadMigrationProtectsWorkAndPlayer: the edit, player or
  * chest on the approach vetoes the patch; a player past its edge does not. */
 SRFixture no_frozen={0};SRMark marks={0};
 SRWorld w={{.seed=2,.gen=SV_CROSSROAD_GEN,.ctx=&no_frozen,.frozen=frozen,.cell_state=empty_cell},
            &marks,remembered,remember};
 sr_protect(w,(BTPos){-1517,21,1353});assert(marks.n==0);
 sr_protect(w,(BTPos){-1515,23,1353});
 assert(marks.n==1&&marks.x==-12&&marks.z==10&&marks.side==0);
 sr_protect(w,(BTPos){-1515,23,1353});assert(marks.n==1);
}
static uint64_t sr_digest(uint64_t h,const void *bytes,size_t n){
 const uint8_t *a=bytes;while(n--)h=(h^*a++)*UINT64_C(1099511628211);return h;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 check_ramp_occupancy();
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 const uint64_t basis=UINT64_C(14695981039346656037);
 uint8_t initial[SC_CS*SC_CS*SC_HEIGHT];
 for(size_t i=0;i<sizeof initial;i++)initial[i]=(uint8_t)((i*31+i/71*7+101)%74);
 unsigned rows=0,changed=0,repaired=0,ocean=0;
 for(;;){
  uint32_t seed;int bio,x,y,z,cx,cz,expected_repair;SRFixture state;
  uint64_t expected_cuts,expected_blocks;
  int n=fscanf(f,"%" SCNu32 " %d %d %d %d %d %d %d %d %d %d %d %" SCNx64 " %" SCNx64,
               &seed,&bio,&x,&y,&z,&state.mode,&state.side,&state.fx,&state.fz,&cx,&cz,&expected_repair,&expected_cuts,&expected_blocks);
  if(n==EOF)break;
  if(n!=14||bio<1||bio>8)return 2;
  SVVillage v={x,y,z,bio,0,SV_CROSSROAD_GEN};
  SRWorld w={{.seed=seed,.gen=SV_CROSSROAD_GEN,.ctx=&state,.frozen=frozen},&state,veto,NULL};
  SXPlan p=sx_plan(v);
  int repair=0;uint64_t ch=basis;
  for(int s=0;s<2;s++){
   SRGrade g;
   if(sr_dry(w,v,p.turn,s,g)){
    repair++;
    for(int i=0;i<SR_COUNT;i++){
     char text[80];int len=snprintf(text,sizeof text,"%d,%d,%d;",g[i][0],g[i][1],g[i][2]);
     assert(len>=0 && (unsigned)len<sizeof text);
     ch=sr_digest(ch,text,(size_t)len);
    }
   }else ch=sr_digest(ch,"-;",2);
  }
  uint8_t blocks[sizeof initial];memcpy(blocks,initial,sizeof blocks);
  sr_build(blocks,w,v,p.turn,cx,cz);
  uint64_t bh=sr_digest(basis,blocks,sizeof blocks);
  if(repair!=expected_repair||ch!=expected_cuts||bh!=expected_blocks){
   fprintf(stderr,"mismatch seed %" PRIu32 ", biome %d, center %d,%d,%d, chunk %d,%d: repairs %d/%d cuts %016" PRIx64 "/%016" PRIx64 " block %016" PRIx64 "/%016" PRIx64 "\n",
           seed,bio,x,y,z,cx,cz,repair,expected_repair,ch,expected_cuts,bh,expected_blocks);
   fclose(f);return 1;
  }
  rows++;changed+=memcmp(blocks,initial,sizeof blocks)!=0;repaired+=(unsigned)repair;ocean+=bio==BTR_COAST;
 }
 fclose(f);
 assert(rows>=12000&&changed>1000&&repaired>100&&ocean>1000);
 printf("Exact Go Crossroads exits: %u chunks (%u changed; %u ocean, %u repaired-approach references), all 8 biomes.\n",rows,changed,ocean,repaired);
 return 0;
}
