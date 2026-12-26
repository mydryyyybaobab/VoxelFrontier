/* Black-box real-input fixture. Uses only public Native APIs, no grants,
 * command console, synthetic blocks, direct state writes or teleports. */
#include "../solo.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static VFState s;
static unsigned frames;
static char msg[VF_TEXT];
static void refresh(void){vf_state(&s);}
static void tick(VFInput in){vf_tick(&in,1);frames++;refresh();}
static void demand(int ok,const char *context){
 if(!ok){fprintf(stderr,"%s at %.2f %.2f %.2f, seed %u frame %u HP %.1f: %s\n",context,s.x,s.y,s.z,s.seed,frames,s.hp,msg);exit(1);}
}
static int floor16(int n){return n>=0?n/16:(n-15)/16;}
static int at(int x,int y,int z){
 uint8_t chunk[VF_CHUNK];assert(y>=0&&y<64);
 int a=floor16(x),b=floor16(z);demand(vf_chunk(a,b,chunk),"read chunk");
 return chunk[(y*16+z-b*16)*16+x-a*16];
}
static int total(const char *id){int n=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(s.bag[i].id,id))n+=s.bag[i].count;return n;}
static int slot(const char *id){
 for(int i=0;i<9;i++)if(!strcmp(s.bag[i].id,id))return i;
 int dest=-1;
 for(int i=0;i<9;i++)if(!s.bag[i].count){dest=i;break;}
 if(dest<0)dest=8;
 for(int j=9;j<VF_SLOTS;j++)if(!strcmp(s.bag[j].id,id)){
  demand(vf_action(VA_SWAP,NULL,j,dest,msg),"hotbar swap");refresh();return dest;
 }
 demand(0,id);return 0;
}
static VFInput aim(double x,double y,double z,int piece){
 double dx=x-s.x,dy=y-s.y-s.eye,dz=z-s.z;
 return (VFInput){.yaw=(float)atan2(dx,dz),.pitch=(float)atan2(dy,hypot(dx,dz)),.slot=piece,.active=1};
}
static void step_to(double x,double z,const char *description){
 int j=0;
 for(;j<200;j++){
  double d=hypot(x-s.x,z-s.z);if(d<.14)break;
  VFInput in=aim(x,s.y+s.eye,z,0);
  in.forward=d>.65?1:(float)fmax(.17,d*.85);in.auto_jump=1;tick(in);
 }
 VFInput idle={.active=1};for(int k=0;k<9;k++)tick(idle);
 demand(j<200&&hypot(x-s.x,z-s.z)<.50,description);
}
static void mine(int x,int y,int z,int b,int piece,const char *kind){
 VFInput in={0};
 static const double sample[]={.5,.08,.92};
 int aimed=0;
 for(int j=0;j<3&&!aimed;j++)for(int k=0;k<3&&!aimed;k++)for(int l=0;l<3&&!aimed;l++){
  in=aim(x+sample[j],y+sample[k],z+sample[l],piece);tick(in);
  aimed=s.target&&s.tx==x&&s.ty==y&&s.tz==z;
 }
 if(!aimed)fprintf(stderr,"Aim %s %d %d %d -> target %d %d %d %d from %.2f %.2f %.2f\n",kind,x,y,z,s.target,s.tx,s.ty,s.tz,s.x,s.y,s.z);
 demand(aimed&&at(x,y,z)==b,kind);
 in.attack=1;
 int j=0;
 for(;j<240;j++){
  tick(in);
  if(j%3==2&&at(x,y,z)!=b)break;
 }
 demand(j<240,kind);
 printf("mined %-5s %d %d %d in %d ticks\n",kind,x,y,z,j+1);
}
static void craft(const char *id,int count){
 for(int j=0;j<count;j++){demand(vf_action(VA_CRAFT,id,0,0,msg),id);refresh();}
 printf("crafted %s x%d interactions (bag count %d)\n",id,count,total(id));
}
static void use(int piece,double x,double y,double z,const char *purpose){
 VFInput in=aim(x,y,z,piece);tick(in);
 demand(vf_action(VA_USE,NULL,piece,0,msg),purpose);refresh();
}
int main(int argc,char **argv){
 demand(argc==2,"workdir/base argument required");
 char name[2048];
 demand(vf_create_classic_world(argv[1],39,name,sizeof name,msg),"new world");refresh();
 assert(s.seed==39&&s.world_gen==2&&s.deaths==0);
 printf("fresh seed %u, spawn %.2f %.2f %.2f\n",s.seed,s.x,s.y,s.z);
 for(int y=24;y<=27;y++)demand(at(1,y,-2)==4,"unmodified oak trunk");
 step_to(1.5,-.50,"walk to oak");
 for(int y=24;y<=27;y++){
  mine(1,y,-2,4,0,"oak");
  for(int j=0;j<105;j++)tick((VFInput){.active=1});
 }
 if(total("log")<4)step_to(1.5,-1.3,"approach physical log drops");
 for(int j=0;j<100;j++)tick((VFInput){.active=1});
 demand(total("log")==4,"four physically collected logs");
 craft("planks",4);craft("stick",1);craft("workbench",1);
 step_to(1.5,.5,"walk to bench construction site");
 use(slot("workbench"),1.5,23.8,1.5,"place workbench");
 demand(at(1,24,1)==15,"placed workbench saved voxel");
 use(0,1.5,24.5,1.5,"open workbench");demand(s.workbench,"workbench station");
 craft("wood_pick",1);demand(total("wood_pick")==1,"wood pick");
 craft("door",1);demand(total("door")==2,"door recipe");
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close workbench");
 step_to(0.5,.5,"walk past workbench, first segment");step_to(.5,2.5,"walk past workbench, second segment");
 step_to(1.5,2.5,"walk to staircase");
 /* A natural layer of grass and three dirt blocks covers the stone seam.
    Dig a normal one-block-down staircase going east; no altered fixtures. */
 for(int dx=0;dx<5;dx++){
  int tx=2+dx,low=23-dx;
  for(int y=23;y>=low;y--){
   int b=at(tx,y,2);
   if(b)mine(tx,y,2,b,b==3?slot("wood_pick"):0,b==3?"stone":b==1?"grass":"dirt");
  }
  step_to(tx+.5,2.5,"descend excavated stair");
  printf("walked down to %.2f %.2f %.2f\n",s.x,s.y,s.z);
 }
 for(int x=7;x<=8;x++){
  for(int y=23;y>=19;y--){
   int b=at(x,y,2);
   if(b)mine(x,y,2,b,b==3?slot("wood_pick"):0,b==3?"stone":b==1?"grass":"dirt");
  }
  step_to(x+.5,2.5,"collect cobble on naturally exposed seam");
  for(int j=0;j<65;j++)tick((VFInput){.active=1});
 }
 demand(total("cobble")>=3,"three physically collected cobble");
 for(int x=7;x>=1;x--)step_to(x+.5,2.5,"walk and autojump up excavated stair");
 use(0,1.5,24.5,1.5,"return to workbench");demand(s.workbench,"workbench after return");
 craft("stone_pick",1);demand(total("stone_pick")==1,"stone pick");demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close workbench");
 step_to(.5,2.5,"walk to door construction site");
 use(slot("door"),.5,23.8,3.5,"place crafted door");
 demand(at(0,24,3)==46&&at(0,25,3)==50,"both closed panels");
 use(slot("door"),.5,25.5,3.1,"open door");
 demand(at(0,24,3)==48&&at(0,25,3)==52,"both open panels");
 int logs=total("log"),cobble=total("cobble");
 demand(vf_close(msg)&&vf_open_existing(name,msg),"save and reopen");refresh();
 demand(total("log")==logs&&total("cobble")==cobble&&total("stone_pick")==1&&at(0,24,3)==48&&at(0,25,3)==52&&s.deaths==0,"preserved progression and open door");
 demand(vf_close(msg),"close test world");
 printf("PASS: clean survival, no deaths, %u genuine game input frames.\n",frames);
 return 0;
}
