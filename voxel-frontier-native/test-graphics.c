#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>
static void capture(SDL_Renderer *r,const char *name){
 if(!name)return;
 SDL_Surface *im=SDL_CreateRGBSurfaceWithFormat(0,WW,WH,32,SDL_PIXELFORMAT_ARGB8888);
 assert(im&&SDL_RenderReadPixels(r,NULL,im->format->format,im->pixels,im->pitch)==0);
 assert(SDL_SaveBMP(im,name)==0);SDL_FreeSurface(im);
}
static uint32_t atlas_hash(void){
 uint32_t h=2166136261u;
 for(size_t i=0;i<sizeof(vf_tiles32)/sizeof(vf_tiles32[0]);i++)
  for(int s=16,j=0;j<4;j++,s=j==2?0:j==3?24:8){h^=(vf_tiles32[i]>>s)&255u;h*=16777619u;}
 return h;
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT],fresh[2048];assert(vf_create_world(argv[1],184763,fresh,sizeof fresh,msg)&&world_gen==2);
 assert(atlas_hash()==2090448636u);
 assert(atlas_layer(1,1,1)==1&&atlas_layer(1,2,-1)==20&&atlas_layer(1,1,-1)==2);
 assert(atlas_layer(20,1,1)==21&&atlas_layer(70,2,1)==61&&atlas_layer(15,1,1)==40);
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *w=SDL_CreateWindow("native style test",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 assert(SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND)==0);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 assert(browser_icon("diamond_pick")&&browser_icon("vf_hand_0")&&browser_icon("oak_stairs"));
 Place town=nearest_site(0,0,GEOVILLAGE);assert(town.valid);
 p.x=town.x+.5;p.z=town.z+9.5;p.y=town.y+1.01;p.time=139;
 p.hp=20;p.food=20;assert(loot_item("iron_pick",1));assert(loot_item("torch",6));assert(loot_item("log",14));
 resident_modern_sync();zone=1;vf_state(&state);state.weather=VF_CLEAR;refill();
 float yaw=2.95f,pitch=-.03f;
 world(yaw,pitch);
 int transitions=0;for(int k=1;k<SW*SH;k++)transitions+=frame[k]!=frame[k-1];
 assert(transitions>12000);
 draw();capture(ren,getenv("VF_GFX_WORLD"));
 set_inventory(1);draw();capture(ren,getenv("VF_GFX_BAG"));set_inventory(0);
 zone=0;menu_draw();capture(ren,getenv("VF_GFX_TITLE"));zone=1;
 uint64_t t0=SDL_GetPerformanceCounter();
 for(int n=0;n<12;n++)world(yaw+n*.002f,pitch);
 double ms=1000.*(SDL_GetPerformanceCounter()-t0)/SDL_GetPerformanceFrequency()/12;
 printf("World textures, icons, perspective, HUD, lighting and actors rendered. Mean CPU world-frame %.1f ms (%dx%d).\n",ms,SW,SH);
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();assert(vf_close(msg));return 0;
}
