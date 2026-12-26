/* Real SDL clicks and native action dispatch over a disposable world. */
#define main vf_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>

static int amount(const char *id){int n=0;for(int j=0;j<VF_SLOTS;j++)if(!strcmp(p.bag[j].id,id))n+=p.bag[j].count;return n;}
static void open_farmer(char msg[VF_TEXT]){
 Creature *m=mobs;int found=0;
 for(int dz=-3;dz<=3&&!found;dz++)for(int dx=-3;dx<=3&&!found;dx++){
  int x=(int)floor(m->x)+dx,z=(int)floor(m->z)+dz;
  if(hypot(dx,dz)<1||hypot(dx,dz)>2.6||!resident_walkable(x,z))continue;
  p.x=x+.5;p.z=z+.5;p.y=m->y;p.eye=1.62;
  double a=m->x-p.x,b=m->z-p.z;
  last.yaw=(float)atan2(a,b);last.pitch=(float)atan2(1.2-p.eye,hypot(a,b));
  if(aim_creature(4.5)==0)found=1;
 }
 assert(found&&vf_action(VA_USE,NULL,0,0,msg)&&p.station==VS_TRADE&&trade_actor==0);
 vf_state(&state);set_inventory(1);assert(pane==VS_TRADE);
}
static void click(int x,int y){inventory_mouse_down(x,y,SDL_BUTTON_LEFT);inventory_mouse_up(x,y);}
int main(int argc,char **argv){
 assert(argc==3);char msg[VF_TEXT]={0};
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
 SDL_Window *w=SDL_CreateWindow("Quest QA",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 assert(vf_open_parity_seed(argv[1],42,msg));zone=1;
 assert(!vf_action(VA_QUEST_ACCEPT,NULL,0,0,msg));
 Place v=nearest_site((int)p.x,(int)p.z,GEOVILLAGE);assert(v.valid);
 p.x=v.x+.5;p.z=v.z+2.5;p.y=v.y+1.01;next_spawn=1e10;resident_modern_sync();
 open_farmer(msg);assert(state.quest.available&&state.quest.offer==8);
 click(550,50);assert(quest_tab);click(280,310);assert(state.quest.active==8&&!state.quest.progress&&state.quest.x==v.x&&state.quest.z==v.z);
 assert(!vf_action(VA_QUEST_ACCEPT,NULL,0,0,msg)&&!vf_action(VA_QUEST_DELIVER,NULL,0,0,msg));
 assert(store(p.bag,"wheat",12));vf_state(&state);
 assert(state.quest.progress==6);trade_draw(0xfff4eed7,0xffd5ddc8,0xffd7b76c);
 SDL_Surface *img=SDL_CreateRGBSurfaceWithFormat(0,WW,WH,32,SDL_PIXELFORMAT_ARGB8888);assert(img);
 assert(SDL_RenderReadPixels(ren,NULL,SDL_PIXELFORMAT_ARGB8888,img->pixels,img->pitch)==0);
 assert(SDL_SaveBMP(img,argv[2])==0);SDL_FreeSurface(img);
 VFStack old[VF_SLOTS];memcpy(old,p.bag,sizeof(old));
 for(int i=0;i<VF_SLOTS;i++)if(!p.bag[i].count){strcpy(p.bag[i].id,"stone");p.bag[i].count=64;}
 VFStack full[VF_SLOTS];memcpy(full,p.bag,sizeof(full));
 assert(!vf_action(VA_QUEST_DELIVER,NULL,0,0,msg)&&!memcmp(full,p.bag,sizeof(full)));
 memcpy(p.bag,old,sizeof(old));
 trade_actor=1;p.x=mobs[1].x;p.y=mobs[1].y;p.z=mobs[1].z;assert(!vf_action(VA_QUEST_DELIVER,NULL,0,0,msg)&&amount("wheat")==12);
 set_inventory(0);assert(vf_close(msg)&&vf_open_existing(argv[1],msg));
 assert(village_quest.role==8&&village_quest.x==v.x&&village_quest.z==v.z&&amount("wheat")==12);
 p.x=v.x+.5;p.z=v.z+2.5;p.y=v.y+1.01;idle_ticks=0;resident_modern_sync();open_farmer(msg);
 click(550,50);assert(state.quest.return_here);click(280,310);assert(!state.quest.active&&state.quest.completed==1&&state.quest.claimed);
 assert(amount("wheat")==6&&amount("emerald")==3&&!vf_action(VA_QUEST_DELIVER,NULL,0,0,msg)&&!vf_action(VA_QUEST_ACCEPT,NULL,0,0,msg));
 p.time+=600.;vf_state(&state);click(280,310);assert(state.quest.active==8);
 click(500,310);assert(!state.quest.active&&state.quest.completed==1);
 set_inventory(0);assert(vf_close(msg)&&vf_open_existing(argv[1],msg)&&village_quest.completed==1&&amount("emerald")==3);
 assert(vf_close(msg));
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 puts("Village quest UI: use on generated farmer, real accept/deliver/cancel clicks, progress, wrong giver/full bag/duplicate refusal, active and reputation reload.");
}
