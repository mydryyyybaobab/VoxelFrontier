#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>

static void tickn(int n,VFInput i){for(int u=0;u<n;u++)vf_tick(&i,1);vf_state(&state);}
static int cnt(const char *name){int n=0;for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,name))n+=p.bag[j].count;return n;}
static int item_slot(const char *name){for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,name))return j;return -1;}
static void give(const char *name,int n){assert(loot_item(name,n));}
static void room(void){
 p.x=.5;p.z=.5;p.y=35.0001;vy=0;grounded=1;
 for(int z=-2;z<=13;z++)for(int x=-3;x<=3;x++){
  assert(put(x,34,z,STONE));
  for(int y=35;y<=39;y++)if(find_container(x,y,z)<0)assert(put(x,y,z,0));
 }
}
int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT]={0};
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *win=SDL_CreateWindow("test",0,0,960,540,SDL_WINDOW_HIDDEN);assert(win);
 ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 zone=1;
 assert(vf_open(argv[1],msg));
 room();
 assert(put(0,35,2,CHEST));
 assert(allow_chest(1,35,2));assert(put(1,35,2,CHEST));
 assert(!allow_chest(2,35,2));
 tickn(1,(VFInput){.pitch=-.39f});
 assert(vf_action(VA_USE,NULL,0,0,msg));vf_state(&state);
 assert(state.storage_count==54);
 give("planks",12);int i=item_slot("planks");assert(i>=0);
 vf_state(&state);set_inventory(1);
 // Normal UI: select a backpack stack then right-click a cell in the first half.
 craft_click(BAGX+(i%9)*BX+8,BAGY+3*BY+8,SDL_BUTTON_LEFT);
 craft_click(BAGX+5,74,SDL_BUTTON_RIGHT);
 assert(cnt("planks")==11&&chest_at(0)->count==1);
 i=item_slot("planks");
 craft_click(BAGX+(i%9)*BX+8,BAGY+3*BY+8,SDL_BUTTON_LEFT);
 craft_click(BAGX+5,70+3*BY+7,SDL_BUTTON_LEFT);
 assert(cnt("planks")==0&&chest_at(27)->count==11);
 assert(!vf_action(VA_CHEST_PUT,NULL,0,54,msg));
 assert(vf_save(msg));assert(vf_close(msg));
 assert(vf_open(argv[1],msg));
 // Open from the opposite side; half order must not flip.
 assert(open_container(1,35,2,CHEST,msg));vf_state(&state);
 assert(state.storage_count==54&&state.storage[0].count==1&&state.storage[27].count==11);
 assert(vf_action(VA_TAKE_HALF,NULL,27,0,msg));assert(cnt("planks")==6&&chest_at(27)->count==5);
 set_inventory(1);
 refill();world(0,-.39f);draw();
 if(getenv("VF_TEST_CAPTURE")){
  SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_ARGB8888);
  assert(s);assert(SDL_RenderReadPixels(ren,NULL,s->format->format,s->pixels,s->pitch)==0);
  assert(SDL_SaveBMP(s,getenv("VF_TEST_CAPTURE"))==0);SDL_FreeSurface(s);
 }
 set_inventory(0);
 assert(put(0,35,3,KILN));assert(open_container(0,35,3,KILN,msg));
 give("iron_ore",2);give("coal",1);
 assert(vf_action(VA_KILN_PUT,NULL,item_slot("iron_ore"),0,msg));
 assert(vf_action(VA_KILN_PUT,NULL,item_slot("coal"),1,msg));
 tickn(705,(VFInput){0});vf_state(&state);
 assert(state.storage[2].count==1&&state.kiln_progress>3&&state.kiln_progress<4);
 assert(vf_close(msg));assert(vf_open(argv[1],msg));
 assert(open_container(0,35,3,KILN,msg));
 tickn(270,(VFInput){0});vf_state(&state);
 assert(state.storage[2].count==2&&state.storage[0].count==0);
 assert(vf_action(VA_KILN_TAKE,NULL,2,0,msg));assert(cnt("iron_ingot")==2);
 room();p.x=-1.5;assert(vf_action(VA_CLOSE,NULL,0,0,msg));
 // Contiguous exposed surface and two full water layers for real deep-water timing.
 for(int x=-3;x<=2;x++)for(int z=3;z<11;z++)for(int y=33;y<=34;y++)assert(put(x,y,z,WATER));
 give("fishing_rod",1);int rod=item_slot("fishing_rod");assert(rod>=0&&rod<9);
 VFInput cast_view={.pitch=-.29f,.slot=rod};
 tickn(1,cast_view);assert(vf_action(VA_USE,NULL,rod,0,msg));
 assert(cast.deep&&cast.at-p.time>=15&&cast.at-p.time<=25);
 assert(vf_action(VA_USE,NULL,rod,0,msg));assert(!cast.active&&cnt("raw_fish")==0);
 assert(vf_action(VA_USE,NULL,rod,0,msg));
 double t=cast.at;
 while(p.time<t+.01)tickn(1,cast_view);
 assert(p.bite&&vf_action(VA_USE,NULL,rod,0,msg)&&!cast.active&&p.bag[rod].durability==47);
 assert(cnt("raw_fish")+cnt("diamond")+cnt("gold_ingot")+cnt("iron_ingot")>=3);
 if(!cnt("raw_fish"))give("raw_fish",1);
 assert(put(-2,35,2,KILN));
 assert(open_container(-2,35,2,KILN,msg));
 give("coal",1);
 assert(vf_action(VA_KILN_PUT,NULL,item_slot("raw_fish"),0,msg));
 assert(vf_action(VA_KILN_PUT,NULL,item_slot("coal"),1,msg));
 tickn(485,cast_view);
 assert(vf_action(VA_KILN_TAKE,NULL,2,0,msg));assert(cnt("cooked_fish")==1);
 int fish=item_slot("cooked_fish");assert(fish>=0&&fish<9);
 p.food=10;tickn(1,(VFInput){.slot=fish,.yaw=3.14159f});assert(vf_action(VA_USE,NULL,fish,0,msg));assert(p.food>=16.9);
 assert(vf_close(msg));
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();
 puts("OK: double chest (54), partial transfer, stable half order and persistence, timed smelt & resume, fishing delay & bite & cook & eat.");
}
