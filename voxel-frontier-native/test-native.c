// Offline integration test: SDL input/UI plus the C gameplay engine.
#define main frontier_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>

static void tick(int n,VFInput i){for(int u=0;u<n;u++)vf_tick(&i,1);vf_state(&state);}
static int count_item(const char *name){int n=0;for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,name))n+=p.bag[j].count;return n;}
static int slot_of(const char *name){for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,name))return j;return -1;}
static void brew(int i,const char *item){selected=slot_of(item);assert(selected>=0);craft_click(CRAFTX+(i%3)*CX+8,CRAFTY+(i/3)*CX+8,SDL_BUTTON_LEFT);}
static void click_manual_grid(void){
 assert(recipe_book);
 craft_click(600,65,SDL_BUTTON_LEFT);
 assert(!recipe_book);
}
static void finish(const char *item){
 int r=result(NULL);assert(r>=0&&!strcmp(recipe[r].id,item));
 craft_click(RESULTX+7,RESULTY+7,SDL_BUTTON_LEFT);
 assert(count_item(item)>0);
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *window=SDL_CreateWindow("Native test",0,0,960,540,SDL_WINDOW_HIDDEN);
 assert(window);
 ren=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 assert(vf_open(argv[1],msg));recipe_count=vf_recipes(recipe,VF_RECIPES);
 assert(recipe_count>=18);
 double x=p.x,z=p.z;
 tick(50,(VFInput){.forward=1});
 assert(hypot(p.x-x,p.z-z)>2);
 double floorY=p.y;
 tick(10,(VFInput){.jump=1});
 assert(p.y>floorY+.4);
 // Install a small localized test scene; nothing is read from real saves.
 p.x=.5;p.z=.5;p.y=34.001;
 for(int i=-2;i<=3;i++)for(int j=-2;j<=4;j++)assert(put(i,33,j,3));
 assert(put(0,35,2,4));assert(put(0,35,3,4));assert(put(0,35,4,4));
 tick(305,(VFInput){.attack=1});
 assert(count_item("log")==3);
 assert(block(0,35,2)==0&&block(0,35,3)==0&&block(0,35,4)==0);
 assert(!vf_action(1,"wood_pick",0,0,msg));
 set_inventory(1);assert(!station);click_manual_grid();
 for(int k=0;k<3;k++){brew(0,"log");finish("planks");}
 for(int k=0;k<2;k++){brew(0,"planks");brew(3,"planks");finish("stick");}
 brew(0,"planks");brew(1,"planks");brew(3,"planks");brew(4,"planks");finish("workbench");
 set_inventory(0);
 assert(put(0,34,2,3));
 int benchSlot=slot_of("workbench");
 assert(benchSlot>=0&&benchSlot<9);
 tick(2,(VFInput){.pitch=-.56f,.slot=benchSlot});
 assert(vf_action(0,NULL,0,0,msg));
 // Place bench in front, then open by looking at the same block.
 assert(count_item("workbench")==0);
 assert(vf_action(0,NULL,0,0,msg));vf_state(&state);assert(state.workbench);
 set_inventory(1);assert(station);click_manual_grid();
 brew(0,"planks");brew(1,"planks");brew(2,"planks");brew(4,"stick");brew(7,"stick");
 refill();world(0,-.28f);draw();
 if(getenv("VF_TEST_CAPTURE")){
  SDL_Surface *image=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_ARGB8888);
  if(image){assert(SDL_RenderReadPixels(ren,NULL,image->format->format,image->pixels,image->pitch)==0);assert(SDL_SaveBMP(image,getenv("VF_TEST_CAPTURE"))==0);SDL_FreeSurface(image);}
 }
 finish("wood_pick");
 set_inventory(0);
 int pickSlot=slot_of("wood_pick");assert(pickSlot>=0&&pickSlot<9);
 assert(put(0,35,3,3));
 tick(80,(VFInput){.yaw=0,.pitch=0,.attack=1,.slot=pickSlot});
 assert(count_item("cobble")>=1&&block(0,35,3)==0);
 unsigned edits=edit_count;
 assert(vf_close(msg));assert(vf_open(argv[1],msg));
 assert(edit_count==edits&&count_item("wood_pick")==1&&count_item("cobble")>=1);
 assert(vf_close(msg));SDL_DestroyRenderer(ren);SDL_DestroyWindow(window);SDL_Quit();
 puts("OK: walk, jump, mine logs, 2x2 planks/sticks/bench, place/open bench, 3x3 pick, mine stone, save and restore.");
}
