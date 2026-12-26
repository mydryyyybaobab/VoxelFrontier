#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==3);char msg[VF_TEXT]={0};assert(vf_open_parity_seed(argv[1],184763,msg));
 FILE *f=fopen(argv[2],"r");assert(f);
 for(int i=0;i<7;i++){
  const int x=4119,y=40,z=4;
  for(int dx=0;dx<35;dx++)for(int dy=0;dy<3;dy++)assert(put(x+dx,y+dy,z,AIR));
  p.x=x+4.5;p.y=y;p.z=z+.5;p.eye=i==5?1.27:1.62;
  p.hp=20;nd_grace=i==2?p.time+1:0;player_hit_at=i==3?p.time+1:0;
  if(i==1)assert(put(x+2,y+1,z,STONE));
  if(i==4)p.z+=.8;
  nd_shots[0]=(NDShot){.p={x+.5,y+1.54,z+.5},.yaw=1.5707963267948966,.speed=i==6?6.1:10.2,.left=i==6?2.3:1.45,.cue=i==6?ND_EMBER:ND_ARROW};
  nd_shot_count=1;
  for(int j=0;j<50;j++){
   nd_flight(.05);int s,k,count;double hp;
   assert(fscanf(f,"%d %d %lf %d",&s,&k,&hp,&count)==4&&s==i&&k==j);
   assert(nd_shot_count==count&&p.hp==hp);
   if(count){
    double a,b,c,d;assert(fscanf(f,"%lf %lf %lf %lf",&a,&b,&c,&d)==4);
    NDShot *o=nd_shots;assert(fabs(a-o->p.x)<1e-8&&fabs(b-o->p.y)<1e-8&&fabs(c-o->p.z)<1e-8&&fabs(d-o->left)<1e-8);
   }
  }
 }
 puts("Exact Go/C swept projectile replay: 350 ticks, seven scenarios.");fclose(f);
}
