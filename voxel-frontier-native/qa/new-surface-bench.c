#include "../solo.c"
#include <assert.h>
#include <time.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));
 p.eye=1.62;p.x=.5;p.y=45.01;p.z=.5;
 for(int x=-24;x<=24;x++)for(int z=-24;z<=24;z++)for(int y=44;y<=49;y++)assert(put(x,y,z,y==44?STONE:AIR));
 memset(mobs,0,sizeof(mobs));
 for(int i=0;i<24;i++){
  double a=i*.261799387799,r=8+i/6;
  mobs[i+3]=(Creature){.x=.5+sin(a)*r,.y=45.01,.z=.5+cos(a)*r,.hp=18,.kind=i%4?MOB_PIG:MOB_ZOMBIE,.alive=1,.ground=1};
 }
 unsigned count=0;clock_t t=clock();
 for(int i=0;i<200;i++){
  for(int j=3;j<27;j++)if(mobs[j].alive){modern_animal_step(mobs+j,.05);count++;}
  p.hp=20;p.time+=.05;
 }
 double end=1000.*(clock()-t)/CLOCKS_PER_SEC;
 assert(count>4000);
 printf("%u mob steps in %.2f CPU ms; %.3f ms/whole 20 Hz tick, no render.\n",count,end,end/200);
}
