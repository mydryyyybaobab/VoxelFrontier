/* Complete the actual bastion from a disposable earned diamond-sword save.
 * The planner reads chunks; movement, combat and pickup use live engine inputs. */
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
 memset(dry,0,sizeof dry);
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
static int find_dry_route(BTPos target,int exact){
 read_walkable();
 int start=i2((int)floor(s.x),(int)floor(s.z)),end=0,found=-1;
 demand(start>=0&&dry[start]>0,"known dry portal landing");
 memset(parent,-1,sizeof parent);parent[start]=start;queue[end++]=start;
 static const int dc[][2]={{1,0},{0,-1},{0,1},{-1,0}};
 for(int j=0;j<end;j++){
  int k=queue[j],x=X0+k%W,z=Z0+k/W,y=dry[k];
  if((exact?x==target.x&&z==target.z:hypot(x-target.x,z-target.z)<=11)&&abs(y-target.y)<=5){found=k;break;}
  for(int i=0;i<4;i++){
   int n=i2(x+dc[i][0],z+dc[i][1]);
   if(n<0||parent[n]>=0||!dry[n]||abs(dry[n]-y)>1)continue;
   parent[n]=k;queue[end++]=n;
  }
 }
 demand(found>=0,"bounded dry route to actual fortress");
 int len=0;
 for(int q=found;q!=start;q=parent[q])queue[len++]=q;
 printf("Planned %d adjacent walkable cells toward %d %d %d\n",len,target.x,target.y,target.z);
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
static LDFort layout;
static BTPos local(int x,int z){return ld_at(layout,(BTPos){x,30,z});}
static void go_local(int x,int z){
 BTPos p=local(x,z);step_in_depths(p.x,p.z,"walk real fortress corridor");
}
static const VFActor *actor(int type){
 for(int i=0;i<s.actor_count;i++)if(s.actors[i].type==type)return s.actors+i;
 return NULL;
}
static uint32_t cues;
static void fight(int encounter,int ax,int az,const char *loot){
 const BTPos anchor=local(ax,az);
 static const int view_kind[]={13,16,14,15};
 const int type=view_kind[encounter];
 double lastx=anchor.x+.5,lastz=anchor.z+.5;
 int blade=slot("diamond_sword"),streak=0,hits=0,seen=0;
 for(int j=0;j<1950;j++){
  if(total(loot)){
   printf("Recovered %s with %d strikes, HP %.1f, food %.1f.\n",loot,hits,s.hp,s.food);return;
  }
  if(s.hp<=15&&s.bandage_wait<=0&&total("bandage")){
   int bandage=slot("bandage");
   demand(vf_action(VA_USE,NULL,bandage,0,msg),"use naturally earned bandage");refresh();
   blade=slot("diamond_sword");
  }
  const VFActor *a=actor(type);VFInput in={.active=1,.slot=blade,.auto_jump=1};
  if(a){
   seen=1;streak=0;lastx=a->x;lastz=a->z;
   double d=hypot(a->x-s.x,a->z-s.z);
   int cue=a->cue;
   if(cue) cues|=1u<<cue;
   in=aim(a->x,a->y+(encounter==3?1.13:.86),a->z,blade);in.auto_jump=1;
   in.attack=s.actor_target==type;
   if(d>1.6)in.forward=1.f;
   if((cue==VF_CUE_SLASH||cue==VF_CUE_SLAM)&&d<3.1){
    in.forward=d<2.85?-.9f:0;
    in.strafe=.45f;
   }
   if(a->has_target&&d>1.6){
    double r=hypot(a->target_x-s.x,a->target_z-s.z);
    if(r<.8)in.strafe=.9f;
   }
  }else{
   streak++;
   double x=lastx,z=lastz;
   if(seen&&streak>80){
    double phase=(j%280)/28.*6.2831853/10.;
    x+=cos(phase)*.95;z+=sin(phase)*.95;
   }
   in=aim(x,s.y+s.eye,z,blade);in.auto_jump=1;
   if(hypot(x-s.x,z-s.z)>.23)in.forward=.65f;
  }
  uint64_t hits_at=s.strike_seq;
  tick(in);if(s.strike_seq!=hits_at)hits++;
  if(j%300==299)printf("Fight %d: %d input, seen %d, strikes %d, HP %.1f at %.2f %.2f %.2f, cues 0x%x, %s\n",type,j+1,seen,hits,s.hp,s.x,s.y,s.z,cues,s.notice);
  demand(s.hp>5&&!s.deaths&&s.dimension,"bounded earned fight, stop before death");
 }
 demand(0,"encounter or physical drop not reached in bounded fight");
}
int main(int argc,char **argv){
 demand(argc==2,"disposable earned diamond-sword save");
 demand(vf_open_existing(argv[1],msg),"open earned combat kit");refresh();
 demand(s.seed==39&&at(-2,24,2)==60&&total("diamond_sword")==1&&(s.depth_progress&2u)&&!s.deaths,"prior earned kit and discovered fortress");
 use(0,-1.5,24.5,2.5,"enter actual earned gate");
 layout=ld_fort((LDWorld){s.seed,0});
 BTPos fort=local(4148,0);
 int len=find_dry_route(fort,0);
 for(int i=len-1;i>=0;i--)
  step_in_depths(X0+queue[i]%W,Z0+queue[i]/W,"follow surveyed route back");
 for(int x=4148;x<=4155;x++)go_local(x,0); 
 fight(0,4161,-4,"ember_core");
 fight(1,4161,4,"bone_shard");
 for(int x=4164;x<=4171;x++)go_local(x,0);
 fight(2,4177,0,"basalt_seal");
 printf("All three earned seals, cue mask 0x%x; checkpointing.\n",cues);
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"checkpoint and reload physical seals");refresh();
 demand(total("ember_core")&&total("bone_shard")&&total("basalt_seal"),"all three seals reloaded");
 for(int x=4178;x<=4189;x++)go_local(x,0);
 BTPos altar=local(4192,0);
 use(0,altar.x+.5,altar.y+.5,altar.z+.5,"activate genuine altar with three seals");
 demand((s.depth_progress&4u)&&!total("ember_core")&&!total("bone_shard")&&!total("basalt_seal"),"altar consumed all three earned seals");
 fight(3,4189,0,"warden_heart");
 demand(s.depth_progress&8u,"genuine warden defeated");
 use(0,altar.x+.5,altar.y+.5,altar.z+.5,"claim genuine altar reward once");
 demand((s.depth_progress&16u)&&total("depths_blade")==1,"exactly one reward blade");
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"persist the one-time reward");refresh();
 demand((s.depth_progress&16u)&&total("depths_blade")==1,"reloaded boss reward");
 use(0,altar.x+.5,altar.y+.5,altar.z+.5,"revisit altar after reload");
 demand(total("depths_blade")==1,"revisiting altar did not duplicate reward");
 for(int x=4189;x>=4148;x--)go_local(x,0);
 len=find_dry_route((BTPos){4112,30,0},1);
 for(int i=len-1;i>=0;i--)
  step_in_depths(X0+queue[i]%W,Z0+queue[i]/W,"return through surveyed safe route");
 step_in_depths(4112,0,"return to actual portal");
 use(0,4110.5,30.5,.5,"return with real reward");
 demand(!s.dimension&&(s.depth_progress&16u)&&total("depths_blade")==1&&!s.deaths,"alive on surface with unique reward");
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"reload the completed return");refresh();
 demand(!s.dimension&&(s.depth_progress&16u)&&total("depths_blade")==1&&!s.deaths,"unique Blade survives surface reload");
 demand(vf_close(msg),"close completed earned boss save");
 printf("PASS: natural combat, three seals, warden, unique durable altar reward and return; %u input frames.\n",frames);
}
