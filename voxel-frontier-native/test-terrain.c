#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>

static int count_bits(unsigned x){int n=0;for(;x;x>>=1)n+=(x&1u)!=0;return n;}
static void approach(int x,double y,int z){
 p.x=x+.5;p.y=y;p.z=z+.5;vy=0;grounded=1;
}
static int clear_body(int x,int y,int z){
 return solid_at(x,y-1,z)&&!solid_at(x,y,z)&&!solid_at(x,y+1,z);
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *win=SDL_CreateWindow("test",0,0,960,540,SDL_WINDOW_HIDDEN);assert(win);
 ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 assert(vf_open_seed(argv[1],184763u,msg));assert(world_gen==1&&p.seed==184763u);
 assert(clear_body((int)floor(p.x),(int)floor(p.y),(int)floor(p.z)));
 unsigned biomes=0,styles=0;int places=0,obs=0;
 for(int z=-670;z<=670;z+=13)for(int x=-670;x<=670;x+=13){
  int h=geo_height(x,z),b=geo_biome(x,z,h);assert(b>=1&&b<=8);
  biomes|=1u<<(b-1);
 }
 for(int z=-6;z<=6;z++)for(int x=-6;x<=6;x++){
  Place v=choose_site(x,z);
  if(!v.valid)continue;
  if(v.kind==GEOVILLAGE){styles|=1u<<(v.biome-1);places++;}
  else if(v.kind==GEOOBS)obs++;
 }
 assert(count_bits(biomes)==8&&places>=30&&obs>=10);
 assert(count_bits(styles)>=6);
 int cx=(int)floor(p.x/16),cz=(int)floor(p.z/16);
 uint8_t first[VF_CHUNK],other[VF_CHUNK],again[VF_CHUNK];
 assert(vf_chunk(cx,cz,first));assert(vf_chunk(cx+1,cz,other));assert(vf_chunk(cx,cz,again));
 assert(!memcmp(first,again,sizeof(first)));
 Place town=nearest_site(0,0,GEOVILLAGE);
 assert(town.valid);assert(mobs[0].alive&&mobs[1].alive&&mobs[2].alive);
 int doors=0,y=town.y+1;
 // Each door is two blocks high, faces the same cross street, and leads into usable space.
 for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2){
  int x=town.x+a*6,z=town.z+b*3;
  assert(clear_body(x,y,z)&&clear_body(x,y,z-b)&&clear_body(x,y,z+b));
  for(int i=2;i<=6;i++)assert(clear_body(town.x+a*i,y,town.z+b*2));
  doors++;
 }
 approach(town.x+1,y,town.z);explore();assert(discover&EXP_SETTLEMENT);
 // Find a winding, continuous descending entrance with supporting floors.
 int travelled=0;
 for(int a=-4;a<=4&&!travelled;a++)for(int b=-4;b<=4&&!travelled;b++){
  uint32_t r=rnd(key(a,66,b)^p.seed);
  int ex=a*CAVEGRID+23+(int)((r>>9)%16),ez=b*CAVEGRID+7+(int)(r%11);
  int steps=0,previous_y=0,lastx=0;
  for(int d=0;d<25;d++){
   int offset=(int)(sin((d+((r>>20)&3))*0.18)*3.2)-(int)(sin(((r>>20)&3)*.18)*3.2);
   int x=ex+offset,z=ez+d;GeoColumn *c=column(x,z);
   if(!c->cave_y||!clear_body(x,c->cave_y,z)||(steps&&abs(c->cave_y-previous_y)>1)||(steps&&abs(x-lastx)>1))break;
   steps++;lastx=x;previous_y=c->cave_y;
  }
  if(steps>=16){
   travelled=steps;approach(lastx,previous_y,ez+steps-1);explore();assert(discover&EXP_CAVE);
  }
 }
 assert(travelled>=16);
 Place station=nearest_site(town.x,town.z,GEOOBS);assert(station.valid);
 assert(block(station.x,station.y+1,station.z+3)==CHEST);
 for(int d=-5;d<=-2;d++)assert(clear_body(station.x,station.y+1,station.z+d));
 approach(station.x,station.y+1,station.z+1);explore();assert(discover&EXP_OBSERVATORY);
 VFInput v={.pitch=-.45f};
 for(int i=0;i<15;i++)vf_tick(&v,1);
 assert(hit.b==CHEST);
 assert(vf_action(VA_USE,NULL,0,0,msg));assert(discover==15);vf_state(&state);
 assert(state.storage_count==27&&state.storage[0].count==4);
 assert(vf_action(VA_CHEST_TAKE,NULL,0,0,msg));assert(p.bag[0].count==4);
 assert(vf_close(msg));assert(vf_open_seed(argv[1],345u,msg));
 assert(p.seed==184763u&&discover==15);
 assert(vf_chunk(cx,cz,again)&&!memcmp(first,again,sizeof(first)));
 for(int i=0;i<10;i++)vf_tick(&v,1);
 assert(vf_action(VA_USE,NULL,0,0,msg));vf_state(&state);assert(state.storage[0].count==0);
 set_inventory(0);show_journal=1;
 if(getenv("VF_TEST_CAPTURE")){
  refill();world(0,0);draw();
  SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_ARGB8888);assert(s);
  assert(SDL_RenderReadPixels(ren,NULL,s->format->format,s->pixels,s->pitch)==0);
  assert(SDL_SaveBMP(s,getenv("VF_TEST_CAPTURE"))==0);SDL_FreeSurface(s);
 }
 // Build and equip a real lantern, then verify that it changes the rendered pixels.
 assert(put(station.x+1,station.y+1,station.z+1,BENCH));
 bench_x=station.x+1;bench_y=station.y+1;bench_z=station.z+1;p.workbench=1;p.station=VS_BENCH;
 assert(loot_item("copper_ingot",2)&&loot_item("glass",1));
 assert(vf_action(VA_CRAFT,"expedition_lantern",0,0,msg));
 int l=-1;for(int q=0;q<9;q++)if(!strcmp(p.bag[q].id,"expedition_lantern"))l=q;
 assert(l>=0);vf_state(&state);refill();
 slot=(l+1)%9;world(0,0);uint32_t old_frame[SW*SH];memcpy(old_frame,frame,sizeof(old_frame));
 slot=l;world(0,0);assert(memcmp(old_frame,frame,sizeof(old_frame))!=0);
 assert(vf_close(msg));
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();
 printf("OK: %d biomes, %d village material sets, %d settlements, %d observatories, %d reachable doors, %d contiguous descending cuts, all journal entries persist and loot is one-time.\n",
  count_bits(biomes),count_bits(styles),places,obs,doors,travelled);
}
