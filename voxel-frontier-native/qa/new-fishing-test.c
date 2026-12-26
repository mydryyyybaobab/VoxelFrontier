#include "../solo.c"
#include <assert.h>
static void fixture(int layout){
 for(int x=-5;x<=5;x++)for(int z=-3;z<=14;z++)for(int y=42;y<=48;y++){
  int b=y==42?STONE:0;
  if(z>=3&&z<=11&&x>=-3&&x<=3&&(y==43||y==44))b=layout==1&&y==44?40:WATER;
  if(layout==2&&z==2&&x==0&&(y==45||y==46))b=y==45?DOOR_X:DOOR_X+4;
  if(layout==3&&z==3&&x==0&&y==45)b=45;
  assert(put(x,y,z,b));
 }
}
int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"r");assert(f);
 char msg[VF_TEXT];assert(vf_open_parity_seed(argv[2],184763,msg));
 p.x=p.z=.5;p.y=45.01;p.eye=1.62;assert(loot_item("fishing_rod",1));last.slot=0;
 int layout,previous=-1,want,x,y,z,deep,n=0,hits=0;double yaw,pitch,bx,by,bz;
 while(fscanf(f,"%d %lf %lf %d %d %d %d %lf %lf %lf %d",&layout,&yaw,&pitch,&want,&x,&y,&z,&bx,&by,&bz,&deep)==11){
  if(previous!=layout){fixture(layout);previous=layout;}
  clear_cast();last.yaw=(float)yaw;last.pitch=(float)pitch;
  int ok=fish_use(msg);if(ok!=want){fprintf(stderr,"cast layout %d angles %.3f %.3f got %d expected %d\n",layout,yaw,pitch,ok,want);return 1;}
  if(ok){assert(cast.x==x&&cast.y==y&&cast.z==z&&cast.deep==deep);
   assert(hypot(hypot(cast.bx-bx,cast.by-by),cast.bz-bz)<1e-5);
   double delay=cast.at-p.time;assert(deep?(delay>=15&&delay<=25):(delay>=32&&delay<=48));hits++;
  }
  n++;
 }
 fclose(f);assert(n==432&&hits>50);assert(vf_close(msg));
 printf("Native fishing: %d Go ray cases (%d casts), source/flow water, door and torch occlusion, deep classification and delay bounds.\n",n,hits);
}
