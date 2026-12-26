#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>

static int slot_with(const char *id){for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,id))return j;return -1;}
static int amount(const char *id){int n=0;for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,id))n+=p.bag[j].count;return n;}
static void advance(int n,VFInput input2){for(int j=0;j<n;j++)vf_tick(&input2,1);vf_state(&state);}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};zone=1;
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *win=SDL_CreateWindow("test",0,0,960,540,SDL_WINDOW_HIDDEN);assert(win);
 ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 assert(vf_open(argv[1],msg));assert(market_built&&mobs[0].alive&&mobs[1].alive&&mobs[2].alive);
 p.x=.5;p.z=.5;p.y=35.0001;next_spawn=1e10;
 for(int x=-5;x<=5;x++)for(int z=-2;z<=9;z++){
  assert(put(x,34,z,2));
  for(int y=35;y<=39;y++)assert(put(x,y,z,0));
 }
 assert(put(2,34,1,WATER));
 assert(loot_item("wheat_seeds",4));
 int slot1=slot_with("wheat_seeds");
 VFInput down={.pitch=-.90f,.slot=slot1};
 advance(4,down);
 assert(hit.b==2);
 assert(vf_action(VA_USE,NULL,slot1,0,msg));
 assert(ncrops==1&&p.bag[slot1].count==3);
 int x=crops[0].x,y=crops[0].y,z=crops[0].z;double ripe_at=crops[0].grows;
 assert(block(x,y,z)==YWHEAT&&ripe_at-p.time>=52&&ripe_at-p.time<71);
 advance(1800,down);assert(block(x,y,z)==YWHEAT);
 assert(vf_close(msg));assert(vf_open(argv[1],msg));
 assert(ncrops==1&&block(x,y,z)==YWHEAT&&crops[0].grows==ripe_at);
 next_spawn=1e10;while(p.time<ripe_at+.25)advance(1,down);
 assert(block(x,y,z)==30);
 down.attack=1;advance(61,down);
 assert(amount("wheat")==1&&block(x,y,z)==0&&harvest_count==1);
 // Face a generated stall, buy seed through the real SDL trade panel.
 Creature original=mobs[0];
 p.x=original.x;p.z=original.z-2.4;p.y=original.y;vy=0;
 assert(loot_item("wheat",3));advance(1,(VFInput){0});
 assert(vf_action(VA_USE,NULL,0,0,msg));
 vf_state(&state);assert(state.station==VS_TRADE&&state.profession==TRADER_FARM&&state.offer_count==4);
 assert(!vf_action(VA_TRADE,"smith_iron",0,0,msg));assert(amount("wheat")==4);
 set_inventory(1);craft_click(215,116,SDL_BUTTON_LEFT);assert(amount("wheat")==0&&amount("emerald")==1);
 if(getenv("VF_TEST_CAPTURE")){
  refill();world(0,0);draw();
  SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_ARGB8888);
  assert(s);assert(SDL_RenderReadPixels(ren,NULL,s->format->format,s->pixels,s->pitch)==0);
  assert(SDL_SaveBMP(s,getenv("VF_TEST_CAPTURE"))==0);SDL_FreeSurface(s);
 }
 craft_click(215,150,SDL_BUTTON_LEFT);assert(amount("emerald")==0&&amount("wheat_seeds")>=6);
 set_inventory(0);
 // Different vendors, independent sets.
 p.x=mobs[1].x;p.y=mobs[1].y;p.z=mobs[1].z-2.4;advance(1,(VFInput){0});
 assert(vf_action(VA_USE,NULL,0,0,msg));vf_state(&state);assert(state.profession==TRADER_SMITH&&state.offer_count==3);
 assert(vf_action(VA_CLOSE,NULL,0,0,msg));
 p.x=.5;p.z=.5;p.y=35.0001;vy=0;p.time=350;next_spawn=1e10;
 mobs[3]=(Creature){.x=.5,.y=35.0001,.z=3.5,.hp=20,.kind=MOB_ZOMBIE,.alive=1};
 advance(130,(VFInput){0});
 assert(p.hp<20&&mobs[3].z<2.5);
 assert(loot_item("iron_sword",1));int sword=slot_with("iron_sword");
 advance(149,(VFInput){.slot=sword,.attack=1});
 assert(!mobs[3].alive&&p.bag[sword].durability<320);
 mobs[3]=(Creature){.x=.5,.y=35.0001,.z=2.2,.hp=8,.kind=MOB_SHEEP,.alive=1};
 advance(121,(VFInput){.slot=sword,.attack=1,.pitch=-.35f});
 assert(!mobs[3].alive&&amount("wool")==1&&amount("raw_meat")==1);
 assert(vf_close(msg));assert(vf_open(argv[1],msg));assert(harvest_count==1&&amount("wool")==1);
 assert(vf_close(msg));SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_Quit();
 puts("OK: plant and save mid-growth, harvest, use trade panel, verify professions, zombie chase and melee, sheep drops, reload.");
}
