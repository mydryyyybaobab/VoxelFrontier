#include "browser-ray-port.h"
#include <stdio.h>
typedef struct {int id,mask;} Model;
static int fixture(void *ctx,int x,int y,int z){
 Model *m=ctx;
 if(x==8&&y==21&&z==8)return m->id;
 if(x==8&&((y==19&&z==8)||(y==21&&z==11)))return 3;
 if(y!=21)return 0;
 static const int neighbors[][2]={{7,8},{9,8},{8,7},{8,9}};
 for(int i=0;i<4;i++)if((m->mask&(1<<i))&&x==neighbors[i][0]&&z==neighbors[i][1])return 3;
 return 0;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"r");if(!f)return 2;
 Model m;BPhVec o,d;double limit,t;int b,k,count=0,hits=0;BRCell q,n;
 while((k=fscanf(f,"%d%d%lf%lf%lf%lf%lf%lf%lf%d%d%d%d%d%d%d%lf",&m.id,&m.mask,&o.x,&o.y,&o.z,&d.x,&d.y,&d.z,
  &limit,&b,&q.x,&q.y,&q.z,&n.x,&n.y,&n.z,&t))==17){
  BRHit got=br_block_ray((BPhWorld){fixture,&m},o,d,limit);
  if(got.id!=b||fabs(got.t-t)>1e-11||got.block.x!=q.x||got.block.y!=q.y||got.block.z!=q.z||
    got.normal.x!=n.x||got.normal.y!=n.y||got.normal.z!=n.z){
   fprintf(stderr,"fixture %d kind %d m%d expected block %d t %.17g face %d %d %d; got %d %.17g face %d %d %d\n",
    count,m.id,m.mask,b,t,n.x,n.y,n.z,got.id,got.t,got.normal.x,got.normal.y,got.normal.z);return 1;
  }
  count++;hits+=b!=0;
 }
 fclose(f);
 if(k!=EOF||count!=8400||hits<1200)return 3;
 printf("%d authoritative Go voxel rays matched (%d hits), including shape placement normals.\n",count,hits);
 return 0;
}
