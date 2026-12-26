/* Actual public Native action/tick paths. TEST STAGING: writable empty
 * ground, tools/materials, and water are provided here. No claim that those
 * setup supplies, tilled soil, or initial placements came from survival. */
#include "../solo.c"
#include <assert.h>
static char message[VF_TEXT];
static void api(int kind,const char *id,int from,int to){
 if(!vf_action(kind,id,from,to,message)){
  fprintf(stderr,"action %d %s (%d,%d) at %.3f %.3f %.3f: %s\n",kind,id?id:"-",from,to,p.x,p.y,p.z,message);
  abort();
 }
}
static void stage_pose(double x,double y,double z){
 p.x=x;p.y=y;p.z=z;p.eye=1.62;vy=0;grounded=1;
 parity_motion=(BPhPlayer){.pos={x,y,z},.ground=1};parity_substep=parity_jump_pending=0;
}
static void stage_pad(int xa,int xb,int za,int zb){
 for(int z=za;z<=zb;z++)for(int x=xa;x<=xb;x++){
  assert(put_raw(x,42,z,2));
  for(int y=43;y<=45;y++)assert(put_raw(x,y,z,AIR));
 }
}
static int slot_for(const char *id){
 for(int i=0;i<9;i++)if(!strcmp(id,p.bag[i].id))return i;
 for(int i=9;i<VF_SLOTS;i++)if(!strcmp(id,p.bag[i].id)){
  for(int j=0;j<9;j++)if(!p.bag[j].count){api(VA_SWAP,NULL,i,j);return j;}
 }
 fprintf(stderr,"no hotbar item: %s\n",id);abort();
}
static void pose_aim(double x,double y,double z,int slot){
 double dx=x-p.x,dz=z-p.z,dy=y-p.y-p.eye;
 VFInput in={.yaw=(float)atan2(dx,dz),.pitch=(float)atan2(dy,hypot(dx,dz)),.slot=slot,.active=1};
 vf_tick(&in,3);
}
static void finish(const char *id,int goal){
 VFField d=field_solo_view();assert(d.active.id&&d.active.count==goal);
 api(VA_FIELD_CLAIM,id,0,0);
 assert(!field_solo_view().active.id&&field_solo_view().claimed);
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 assert(vf_open_parity_seed(argv[1],39,message));
 stage_pad(-4,6,-2,12);
 stage_pose(.5,43.0001,.5);
 p.time=601;api(VA_FIELD_ACCEPT,"torches",0,0);
 assert(store(p.bag,"torch",3)); /* setup only; no milestone until a Go-style source event */
 for(int x=0;x<3;x++){int slot=slot_for("torch");pose_aim(x+.5,42.7,2.5,slot);api(VA_USE,NULL,slot,0);}
 for(int x=0;x<3;x++)assert(block(x,43,2)==45);
 finish("torches",3);assert(!(p.survival_flags&8));
 for(int x=0;x<3;x++)assert(put_raw(x,43,2,AIR));

 p.time=1201;api(VA_FIELD_ACCEPT,"angling",0,0);
 for(int x=-3;x<=2;x++)for(int z=3;z<11;z++)for(int y=41;y<=42;y++)assert(put_raw(x,y,z,WATER));
 stage_pose(-1.5,43.0001,.5);
 assert(store(p.bag,"fishing_rod",1));int rod=slot_for("fishing_rod");
 VFInput cast_aim={.pitch=-.29f,.slot=rod,.active=1};
 vf_tick(&cast_aim,3);api(VA_USE,NULL,rod,0);assert(cast.deep);
 api(VA_USE,NULL,rod,0);assert(!cast.active&&field_solo_count()==0); /* early reel */
 int tries=0;
 while(field_solo_count()<3&&tries++<8){
  api(VA_USE,NULL,rod,0);
  assert(cast.deep&&cast.at-p.time>=15&&cast.at-p.time<=25);
  double at=cast.at;
  for(int j=0;p.time<at+.02&&j<400;j++)vf_tick(&cast_aim,5);
  assert(cast.active&&p.bite);
  api(VA_USE,NULL,rod,0);
 }
 assert(tries<=8);finish("angling",3);

 p.time=1801;stage_pad(0,75,7,9);stage_pose(.5,43.0001,8.5);api(VA_FIELD_ACCEPT,"scout",0,0);
 VFInput walk={.yaw=1.570796327f,.forward=1,.active=1};
 for(int j=0;j<2800&&field_solo_count()<4;j++)vf_tick(&walk,1);
 assert(p.x>68&&fabs(p.z-8.5)<.01);
 finish("scout",4);

 p.time=2401;stage_pad(-4,6,-2,12);stage_pose(.5,43.0001,.5);api(VA_FIELD_ACCEPT,"garden",0,0);
 assert(store(p.bag,"carrot",3));
 for(int x=0;x<3;x++){int slot=slot_for("carrot");pose_aim(x+.5,42.7,2.5,slot);api(VA_USE,NULL,slot,0);}
 for(int x=0;x<3;x++)assert(block(x,43,2)==YCARROT);
 finish("garden",3);

 /* Staged physical log pickup, not an assertion of naturally felled timber.
  * Clean no-grant logs, crafting and stone are exercised independently. */
 VFStack log={.id="log",.count=1};
 assert(add_drop(log,p.x,p.y,p.z,0));
 VFInput idle={.active=1};
 for(int j=0;j<65;j++)vf_tick(&idle,1);
 assert(p.survival_flags==1);
 assert(store(p.bag,"planks",4));api(VA_CRAFT,"workbench",0,0);assert(p.survival_flags==3);
 assert(put_raw(0,43,1,BENCH));pose_aim(.5,43.4,1.5,0);api(VA_USE,NULL,0,0);
 assert(store(p.bag,"planks",3)&&store(p.bag,"stick",2));
 api(VA_CRAFT,"wood_pick",0,0);assert(p.survival_flags==7);
 assert(store(p.bag,"coal",1)&&store(p.bag,"stick",1));
 api(VA_CRAFT,"torch",0,0);assert(p.survival_flags==15);
 assert(put_raw(1,43,1,KILN));pose_aim(1.5,43.4,1.5,0);api(VA_USE,NULL,0,0);
 assert(store(p.bag,"iron_ore",1)&&store(p.bag,"coal",1));
 api(VA_KILN_PUT,NULL,slot_for("iron_ore"),0);api(VA_KILN_PUT,NULL,slot_for("coal"),1);
 for(int j=0;j<482;j++)vf_tick(&idle,1);
 assert(p.survival_flags==15);api(VA_KILN_TAKE,NULL,2,0);assert(p.survival_flags==31);
 assert(vf_close(message)&&vf_open_existing(argv[1],message));
 assert(p.survival_flags==31&&field_solo_view().marks==4&&vf_close(message));
 char offline[2048];int n=snprintf(offline,sizeof(offline),"%s.grants",argv[1]);assert(n>0&&(size_t)n<sizeof(offline));
 assert(vf_open_parity_seed(offline,39,message));
 static const char *grants[]={"/give log","/give workbench","/give wood_pick","/give torch","/give iron_ingot"};
 for(size_t i=0;i<sizeof(grants)/sizeof(*grants);i++){
  assert(vf_command(grants[i],message)==1&&!p.survival_flags);
  vf_tick(&idle,3);assert(!p.survival_flags);
 }
 assert(vf_save(message)&&!p.survival_flags&&vf_close(message)&&vf_open_existing(offline,message));
 assert(p.survival_flags==31&&vf_close(message));
 puts("Native field source events: real torches, deep casts, walking 4 chunk centers and planting; logs pickup, crafting, kiln retrieval and 5 milestones persist. Console grants teach only on reload. Materials/test terrain separately staged.");
}
