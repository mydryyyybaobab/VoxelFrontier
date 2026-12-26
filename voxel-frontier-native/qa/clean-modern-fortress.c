/* Further continuation from a disposable seed-39 earned portal save.
 * Natural route is planned from read-only chunks; game movement is VFInput. */
#define main clean_stone_survival_main
#include "clean-modern-survival.c"
#undef main
#include "legacy-depths-browser.h"
enum { X0=4105,Z0=-186,W=546,H=267,C=W*H };
static signed char dry[C];
static int parent[C],queue[C];
static int i2(int x,int z){
 return x>=X0&&x<X0+W&&z>=Z0&&z<Z0+H?(z-Z0)*W+x-X0:-1;
}
static int plausible_floor(int b){return b==56||b==57||b==58||b==64;}
static int open_above(int b){return b==0||b==45||b==55;}
static void read_walkable(void){
 for(int cz=floor16(Z0);cz<=floor16(Z0+H-1);cz++)for(int cx=floor16(X0);cx<=floor16(X0+W-1);cx++){
  uint8_t blocks[VF_CHUNK];demand(vf_chunk(cx,cz,blocks),"read natural Depths route");
  for(int z=0;z<16;z++)for(int x=0;x<16;x++){
   int k=i2(cx*16+x,cz*16+z);
   if(k<0)continue;
   for(int y=34;y>=14;y--){
    int b=blocks[(y*16+z)*16+x];
    if(b==59)break;
    if(plausible_floor(b)&&open_above(blocks[((y+1)*16+z)*16+x])&&open_above(blocks[((y+2)*16+z)*16+x])){
     dry[k]=(signed char)(y+1);break;
    }
   }
  }
 }
}
static int natural_fortress_route(BTPos target){
 read_walkable();
 int start=i2((int)floor(s.x),(int)floor(s.z)),end=0,found=-1;
 demand(start>=0&&dry[start]>0,"known dry portal landing");
 memset(parent,-1,sizeof parent);parent[start]=start;queue[end++]=start;
 static const int dc[][2]={{1,0},{0,-1},{0,1},{-1,0}};
 for(int j=0;j<end;j++){
  int k=queue[j],x=X0+k%W,z=Z0+k/W,y=dry[k];
  if(hypot(x-target.x,z-target.z)<=11&&abs(y-target.y)<=5){found=k;break;}
  for(int i=0;i<4;i++){
   int n=i2(x+dc[i][0],z+dc[i][1]);
   if(n<0||parent[n]>=0||!dry[n]||abs(dry[n]-y)>1)continue;
   parent[n]=k;queue[end++]=n;
  }
 }
 demand(found>=0,"bounded dry route to actual fortress");
 int len=0;
 for(int q=found;q!=start;q=parent[q])queue[len++]=q;
 printf("Planned %d adjacent walkable cells to fortress at %d %d %d\n",len,target.x,target.y,target.z);
 return len;
}
static void step_in_depths(int x,int z,const char *purpose){
 int turns=0;float desired=(float)atan2(x+.5-s.x,z+.5-s.z);
 for(;turns<180;turns++){
  if(hypot(x+.5-s.x,z+.5-s.z)<.30)break;
  VFInput q=aim(x+.5,s.y+s.eye,z+.5,0);
  q.forward=.8f; q.auto_jump=1;tick(q);desired=q.yaw;
 }
 VFInput idle={.yaw=desired,.active=1};
 for(int i=0;i<6;i++)tick(idle);
 if(turns==180)fprintf(stderr,"Failed Depths step target %d %d, floor %d, real distance %.3f\n",x,z,dry[i2(x,z)],hypot(x+.5-s.x,z+.5-s.z));
 demand(turns<180&&s.hp>10&&!s.deaths&&s.dimension,purpose);
}
int main(int argc,char **argv){
 demand(argc==2,"disposable earned portal world path");
 demand(vf_open_existing(argv[1],msg),"open earned portal save");refresh();
 demand(s.seed==39&&at(-2,24,2)==60&&total("iron_pick")==1&&total("diamond")==1&&!s.deaths,"prior earned progression");
 use(0,-1.5,24.5,2.5,"enter actually crafted portal");
 demand(s.dimension&&fabs(s.x-4112.5)<.01,"earned portal route begins");
 BTPos fort=ld_at(ld_fort((LDWorld){s.seed,0}),(BTPos){4148,30,0});
 int len=natural_fortress_route(fort);
 for(int i=len-1;i>=0;i--){
  int z=Z0+queue[i]/W,x=X0+queue[i]%W;
  step_in_depths(x,z,"natural Depths walk to fortress");
  if(i%80==0)printf("Depths waypoint %d/%d: %.2f %.2f %.2f hp %.1f\n",len-i,len,s.x,s.y,s.z,s.hp);
 }
 demand((s.depth_progress&2u)!=0&&s.hp>10&&!s.deaths,"actual fortress discovery, no staged visit");
 printf("Fortress discovered with earned kit, %u inputs; no boss attempted.\n",frames);
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"save/reload reached fortress");refresh();
 demand(s.dimension&&(s.depth_progress&2u),"persistent fortress discovery");
 for(int i=1;i<len;i++){
  int z=Z0+queue[i]/W,x=X0+queue[i]%W;
  step_in_depths(x,z,"walk back from fortress");
 }
 step_in_depths(4112,0,"return to actual arrival gate");
 use(0,4110.5,30.5,.5,"return via original realm gate");
 demand(!s.dimension&&(s.depth_progress&2u)&&s.deaths==0,"safe actual return with discovered fortress");
 printf("PASS: reached, saved and walked back from the fortress, %u input frames, no deaths.\n",frames);
 demand(vf_close(msg),"save survey and return");
}
