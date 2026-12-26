#include "browser-physics.h"
#include <stdio.h>
static int world(void *ctx,int x,int y,int z){
 (void)x;int s=*(int*)ctx;
 if(y==20&&(s!=5||z<3))return 3;
 if(s==1&&z==3&&y==21)return 3;
 if(s==2&&z==3&&y==21)return 80;
 if(s==2&&z==4&&y==21)return 85;
 if(s==3&&z>=0&&z<=3&&y>=21&&y<=22)return y==21?16:39;
 if(s==3&&z>=4&&y==21)return 3;
 if(s==4&&z==3&&y==21)return 46;
 if(s==4&&z==3&&y==22)return 50;
 if(s==6&&z>=2&&z<=4&&y==23)return 3;
 return 0;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"r");if(!f)return 2;
 BPhPlayer p={0};BPhInput i;int s,k,ground,crouch,n=0,read,falls=0;
 double a[9],hp=20;
 while((read=fscanf(f,"%d%d%lf%lf%lf%d%d%d%d%lf%lf%lf%lf%lf%lf%lf%lf%d%d%lf",
  &s,&k,&i.forward,&i.strafe,&i.yaw,&i.jump,&i.crouch,&i.sprint,&i.auto_jump,
  a,a+1,a+2,a+3,a+4,a+5,a+6,a+7,&ground,&crouch,a+8))==20){
  if(!k){p=(BPhPlayer){.pos={.5,s==7?43:21.001,.5},.ground=s!=7,.knock={s==0?1:0,0,s==0?.5:0}};hp=20;}
  BPhResult r=bph_step((BPhWorld){world,&s},&p,i,20,.05);
  hp-=r.fall_damage;
  falls+=r.fall_damage>0;
  double got[]={p.pos.x,p.pos.y,p.pos.z,p.vy,p.move.x,p.move.z,p.knock.x,p.knock.z,hp};
  for(int j=0;j<9;j++)if(fabs(a[j]-got[j])>1e-9){
   fprintf(stderr,"scenario %d frame %d field %d expected %.17g got %.17g\n",s,k,j,a[j],got[j]);return 1;
  }
  if(p.ground!=ground||p.crouch!=crouch)return 3;
  n++;
 }
 fclose(f);if(read!=EOF||n!=800||falls<1)return 4;
 printf("Go-authoritative player physics: %d steps (%d damaging falls) matched.\n",n,falls);
 return 0;
}
