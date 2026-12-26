/* Read-only waypoint planning plus real player input; isolated seed 23. */
#define main clean_stone_survival_main
#include "clean-modern-survival.c"
#undef main
static void seek_wool(void){
 int sword=slot("wood_sword");
 for(int j=0;j<3600;j++){
  if(total("wool"))return;
  double best=26;VFActor *prey=NULL;
  for(int i=0;i<s.actor_count;i++){
   VFActor *a=&s.actors[i];double d=hypot(a->x-s.x,a->z-s.z);
   if(a->type==3&&d<best&&fabs(a->y-s.y)<2.5){best=d;prey=a;}
  }
  if(!prey){tick((VFInput){.active=1});continue;}
  VFInput in=aim(prey->x,prey->y+.49,prey->z,sword);
  in.auto_jump=1;in.forward=best>1.9?1:0;in.sprint=best>4;in.attack=s.actor_target==3;
  tick(in);
 }
 demand(0,"bounded natural sheep hunt");
}
enum { N=51, CELLS=N*N };
static short surface[CELLS],parent[CELLS],queue[CELLS];
static int wx,wz;
static int pos(int x,int z){x-=wx;z-=wz;if(x<0||x>=N||z<0||z>=N)return -1;return z*N+x;}
static int terrain_y(int x,int z){
 for(int y=35;y>=19;y--){
  int b=at(x,y,z);
  if(b==1||b==2||b==3||b==6||b==17||b==8){
   if(!at(x,y+1,z)&&!at(x,y+2,z))return y+1;
   return 0;
  }
  if(b==16||b==4)return 0;
 }
 return 0;
}
static void walk_bank(int bx,int bz){
 int x=(int)floor(s.x),z=(int)floor(s.z);
 wx=(x+bx)/2-N/2;wz=(z+bz)/2-N/2;
 int a=pos(x,z),b=pos(bx,bz),end=0;
 demand(a>=0&&b>=0,"walk plan box");
 memset(parent,-1,sizeof parent);memset(surface,-1,sizeof surface);
 parent[a]=(short)a;queue[end++]=(short)a;surface[a]=(short)floor(s.y);
 int dirs[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
 for(int j=0;j<end&&parent[b]<0;j++){
  int k=queue[j],px=wx+k%N,pz=wz+k/N;
  for(int d=0;d<4;d++){
   int xx=px+dirs[d][0],zz=pz+dirs[d][1],n=pos(xx,zz);
   if(n<0||parent[n]>=0)continue;
   if(surface[n]<0)surface[n]=(short)terrain_y(xx,zz);
   if(!surface[n]||abs(surface[n]-surface[k])>1)continue;
   parent[n]=(short)k;queue[end++]=(short)n;
  }
 }
 demand(parent[b]>=0,"dry walkable route to natural fishing bank");
 short path[CELLS];int n=0;
 for(int j=b;j!=a;j=parent[j])path[n++]=(short)j;
 for(int j=n-1;j>=0;j--)step_to(wx+path[j]%N+.5,wz+path[j]/N+.5,"walk to natural fishing bank");
}
int main(int argc,char **argv){
 demand(argc==2,"workdir/base argument required");
 char name[2048];
 demand(vf_create_classic_world(argv[1],23,name,sizeof name,msg),"create clean fishing world");refresh();
 printf("seed %u spawn %.2f %.2f %.2f\n",s.seed,s.x,s.y,s.z);
 /* The base oak one block south of spawn is natural; leave the final trunk
    until the four lower log blocks have been physically collected. */
 for(int y=25;y<=27;y++){
  mine(45,y,-55,4,0,"oak");
  for(int k=0;k<98;k++)tick((VFInput){.active=1});
 }
 if(total("log")<3)step_to(45.5,-55.2,"walk to falling logs");
 for(int k=0;k<75;k++)tick((VFInput){.active=1});
 demand(total("log")>=3,"three natural logs");
 craft("planks",3);craft("stick",2);craft("workbench",1);
 step_to(46.5,-55.5,"walk to workbench site");
 int bx=47,bz=-55,y=terrain_y(bx,bz);demand(y>0,"natural support for bench");
 use(slot("workbench"),bx+.5,y-.06,bz+.5,"place workbench");
 demand(at(bx,y,bz)==15,"bench is placed");
 use(0,bx+.5,y+.6,bz+.5,"open workbench");craft("wood_sword",1);
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"leave workbench for sheep");
 seek_wool();
 printf("Collected naturally spawned sheep wool at %.2f %.2f %.2f.\n",s.x,s.y,s.z);
 walk_bank(46,-55);
 use(0,bx+.5,y+.6,bz+.5,"return to workbench with wool");craft("fishing_rod",1);
 demand(total("fishing_rod")==1,"rod from earned sticks and wool");
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close workbench");
 walk_bank(34,-46);
 demand(at(34,20,-45)==16,"unaltered open natural water");
 int rod=slot("fishing_rod");
 use(rod,34.5,20.90,-44.5,"cast in natural water");
 demand(s.fishing&&!s.bite,"cast without instant catch");
 int wait=0;while(s.fishing&&!s.bite&&wait<3000){tick((VFInput){.slot=rod,.active=1});wait++;}
 demand(s.fishing&&s.bite&&wait>=15*60,"actual timed bite");
 use(rod,34.5,20.90,-44.5,"reel at the bite");
 demand(total("raw_fish")==1&&!s.fishing&&s.bag[rod].durability==47,"first caught fish and rod wear");
 demand(vf_close(msg)&&vf_open_existing(name,msg),"save and reopen earned catch");refresh();
 demand(total("raw_fish")==1&&total("fishing_rod")==1&&s.deaths==0,"persistent natural catch and rod");
 printf("PASS: fish caught after %d wait inputs, %u total, zero deaths.\n",wait,frames);
 demand(vf_close(msg),"close fishing world");
}
