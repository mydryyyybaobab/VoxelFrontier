#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>
static void tickn(int n,VFInput in){for(int j=0;j<n;j++)vf_tick(&in,1);vf_state(&state);}
static void at(double x,double y,double z){p.x=x;p.y=y;p.z=z;vy=0;grounded=1;}
static int slotof(const char *id){for(int j=0;j<9;j++)if(!strcmp(p.bag[j].id,id))return j;return -1;}
static int playerslot(const char *id){int n=slotof(id);if(n<0){fprintf(stderr,"missing %s\n",id);for(int q=0;q<VF_SLOTS;q++)if(p.bag[q].count)fprintf(stderr,"%d %s %d\n",q,p.bag[q].id,p.bag[q].count);}assert(n>=0);return n;}
static void pad(void){
 for(int x=-4;x<5;x++)for(int z=-7;z<15;z++){
  assert(put(x,33,z,STONE));
  for(int y=34;y<39;y++)assert(put(x,y,z,AIR));
 }
 at(.5,34.001,.5);next_spawn=1e8;
}
static void go_to(double z,int sprint){
 assert(z>=p.z);
 for(int j=0;j<800&&p.z<z;j++)tickn(1,(VFInput){.forward=1,.sprint=sprint,.auto_jump=1});
 assert(p.z>z-.02);
}
static void strike_guard(int j,int sword){
 int n=MOB_LIMIT-3+j;
 for(int i=0;i<900&&mobs[n].alive&&in_depths();i++){
  Creature a=mobs[n];double x=a.x-p.x,z=a.z-p.z;
  double d=hypot(x,z), pitch=atan2(a.y+1.03-p.y-p.eye,d);
  VFInput in={.yaw=(float)atan2(x,z),.pitch=(float)pitch,.slot=sword,.forward=d>2.45?1:0,.attack=d<3.48,.sprint=1,.auto_jump=1};
  tickn(1,in);
 }
 assert(in_depths()&&!mobs[n].alive&&(depths.wins&(1u<<j)));
}
int main(int argc,char **argv){
 assert(argc==2);char err[VF_TEXT]={0};zone=1;
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *win=SDL_CreateWindow("test",0,0,960,540,SDL_WINDOW_HIDDEN);assert(win);
 ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 assert(vf_open(argv[1],err));pad();
 assert(put(1,34,0,BENCH));bench_x=1;bench_y=34;bench_z=0;p.station=VS_BENCH;p.workbench=1;
 assert(loot_item("stone",9)&&loot_item("planks",8)&&loot_item("cobble",4)&&loot_item("copper_ingot",2)&&loot_item("glass",1));
 assert(vf_action(VA_CRAFT,"stone_slab",0,0,err));assert(vf_action(VA_CRAFT,"stone_stairs",0,0,err));
 assert(vf_action(VA_CRAFT,"door",0,0,err));assert(vf_action(VA_CRAFT,"depths_gate",0,0,err));
 // Place one half, climb it, then add the second half on the same cell.
 tickn(1,(VFInput){.pitch=-1.00f,.slot=playerslot("stone_slab")});
 assert(vf_action(VA_USE,NULL,0,0,err));assert(is_shape(block(0,34,1)));
 go_to(1.40,0);assert(p.y>34.47&&p.y<34.55);
 at(.5,34.001,.5);tickn(1,(VFInput){.pitch=-.79f,.slot=playerslot("stone_slab")});
 assert(vf_action(VA_USE,NULL,0,0,err));assert(shape_state(block(0,34,1))==2);
 // Step stair upper tread and verify a two-block door opens and closes together.
 assert(put(0,34,1,AIR));
 tickn(1,(VFInput){.pitch=-1.00f,.slot=playerslot("stone_stairs")});
 assert(vf_action(VA_USE,NULL,0,0,err));assert(is_shape(block(0,34,1))&&shape_state(block(0,34,1))>=3);
 go_to(1.76,0);assert(p.y>34.95&&p.y<35.1);
 at(.5,34.001,.5);assert(put(0,34,1,AIR));
 tickn(1,(VFInput){.pitch=-.62f,.slot=playerslot("door")});assert(vf_action(VA_USE,NULL,0,0,err));
 int dz=is_door(block(0,34,1))?1:2;
 int closed=block(0,34,dz);assert(is_door(closed));assert(block(0,35,dz)==closed+4);
 tickn(1,(VFInput){.pitch=-.12f});assert(vf_action(VA_USE,NULL,0,0,err));assert(block(0,34,dz)==closed+2);
 go_to(dz+.6,0);assert(p.z>dz+.5);
 at(.5,34.001,.5);assert(put(0,34,dz,AIR));assert(put(0,35,dz,AIR));
 tickn(1,(VFInput){.pitch=-.75f,.slot=playerslot("depths_gate")});assert(vf_action(VA_USE,NULL,0,0,err));
 tickn(1,(VFInput){.pitch=-.56f});assert(vf_action(VA_USE,NULL,0,0,err));
 assert(in_depths()&&depths.return_valid&&p.z==.5);
 uint8_t c[VF_CHUNK];assert(vf_chunk(DEPTH_X/16,0,c));
 assert(!depths_use(D_ALTAR,err)&&depths.prize==0);
 assert(loot_item("iron_sword",1));int sword=playerslot("iron_sword");
 go_to(24.6,1);
 for(int i=0;i<3;i++){
  strike_guard(i,sword);
  if(i<2){p.hp=20;player_hit_at=p.time+1.1;}
 }
 assert(depths.wins==7&&in_depths());
 go_to(45.05,0);
 tickn(1,(VFInput){.pitch=-.58f,.slot=sword});
 assert(hit.b==D_ALTAR&&vf_action(VA_USE,NULL,0,0,err));
 int blade=playerslot("depths_blade");assert(p.bag[blade].durability==1250&&depths.prize);
 assert(!vf_action(VA_USE,NULL,0,0,err));
 assert(vf_close(err));assert(vf_open(argv[1],err));assert(in_depths()&&depths.wins==7&&depths.prize&&slotof("depths_blade")>=0);
 VFState v;vf_state(&v);state=v;slot=blade;refill();world(0,-.2f);draw();
 if(getenv("VF_TEST_CAPTURE")){
  SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_ARGB8888);assert(s);
  assert(SDL_RenderReadPixels(ren,NULL,s->format->format,s->pixels,s->pitch)==0);
  assert(SDL_SaveBMP(s,getenv("VF_TEST_CAPTURE"))==0);SDL_FreeSurface(s);
 }
 assert(depths_use(D_GATE,err));assert(!in_depths()&&fabs(p.x-.5)<.01&&fabs(p.z-.5)<.01);
 assert(vf_close(err));SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();
 puts("OK: native slab, double slab, stairs, dual-block door, aperture, portal, bridge, three encounters, one-time blade, same realm on reload and return.");
}
