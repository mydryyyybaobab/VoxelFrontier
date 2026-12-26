/* Real SDL menu/click handlers over disposable synthetic worlds. The bench
 * fixture is staged after the clean-world assertion; not a survival speedrun. */
#define main vf_user_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
static void bagpoint(int i,int *x,int *y){
 int q=i<9?i+27:i-9;*x=BAGX+(q%9)*BX+10;*y=BAGY+(q/9)*BY+10;
}
static int bag_count(const char *id){int n=0;for(int k=0;k<VF_SLOTS;k++)if(!strcmp(p.bag[k].id,id))n+=p.bag[k].count;return n;}
static void new42(void){
 menu_click(235,357);assert(zone==5);
 menu_text("42");menu_click(240,340);assert(zone==1&&state.seed==42&&state.world_gen==2&&parity_world.villages.gen==BTR_BALANCED_GEN&&edit_count==0);
 for(int i=0;i<VF_SLOTS;i++)assert(!state.bag[i].count);
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};snprintf(save_name,sizeof(save_name),"%s/frontier-c.txt",argv[1]);
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
 SDL_Window *w=SDL_CreateWindow("User menu fixture",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 menu_click(240,243);assert(zone==6&&world_count==0);menu_key((SDL_KeyboardEvent){.keysym.sym=SDLK_ESCAPE},&(int){1});assert(zone==0);
 new42();field_screen_set(1);assert(field_click(290,450)==1&&field_screen==4);assert(field_click(230,466)==1&&field_screen==1);field_screen_set(0);char first[2048];snprintf(first,sizeof(first),"%s",save_path);
 chat_toggle(1);chat_input("/seed");chat_send();assert(strstr(chat_result,"42")&&solo_chat_count==1);
 char ru[515];for(int i=0;i<256;i++){ru[2*i]=(char)0xd0;ru[2*i+1]=(char)0x96;}ru[512]=0;
 chat_input(ru);chat_input("x");assert(vf_chat_char_count(chat_edit,strlen(chat_edit))==256);chat_send();assert(solo_chat_count==2);chat_toggle(0);
 /* Controlled placement fixture to exercise the actual clickable recipe book. */
 for(int x=-2;x<=3;x++)for(int z=-2;z<=5;z++){assert(put(x,44,z,STONE));for(int y=45;y<=50;y++)assert(put(x,y,z,AIR));}
 p.x=.5;p.y=45.01;p.z=.5;p.eye=1.62;assert(loot_item("planks",6));assert(put(0,45,2,BENCH));
 last.yaw=0;last.pitch=-.38f;assert(vf_action(VA_USE,NULL,0,0,msg));vf_state(&state);set_inventory(1);assert(recipe_book&&station);
 int ids[VF_RECIPES],n=book_visible(ids),at=-1;for(int i=0;i<n;i++)if(!strcmp(recipe[ids[i]].id,"door"))at=i;
 assert(at>=0);for(int i=0;i<at/4;i++)book_click(400,260);
 book_click(250,120+(at%4)*33);assert(book_selected==ids[at]);
 VFStack preview[9];book_pattern(&recipe[book_selected],preview);int cells=0;for(int i=0;i<9;i++)if(preview[i].count){assert(!strcmp(preview[i].id,"planks"));cells++;}
 assert(cells==6);book_click(600,250);assert(bag_count("door")==2);
 int source=-1;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(state.bag[i].id,"door")){source=i;break;}assert(source>=0);
 int target=source==10?11:10,sx,sy,tx,ty;assert(!state.bag[target].count);
 bagpoint(source,&sx,&sy);bagpoint(target,&tx,&ty);SDL_SetModState(KMOD_SHIFT);
 inventory_mouse_down(sx,sy,SDL_BUTTON_LEFT);inventory_mouse_motion(tx,ty);inventory_mouse_up(tx,ty);SDL_SetModState(KMOD_NONE);
 assert(p.bag[source].count==1&&p.bag[target].count==1);set_inventory(0);
 assert(put(0,45,2,CHEST));last.pitch=-.38f;assert(vf_action(VA_USE,NULL,0,0,msg));vf_state(&state);set_inventory(1);assert(pane==VS_CHEST);
 inventory_mouse_down(sx,sy,SDL_BUTTON_LEFT);inventory_mouse_motion(BAGX+10,80);inventory_mouse_up(BAGX+10,80);
 assert(!p.bag[source].count&&containers[station_idx].bag[0].count==1);
 inventory_mouse_down(BAGX+10,80,SDL_BUTTON_LEFT);inventory_mouse_motion(sx,sy);inventory_mouse_up(sx,sy);
 assert(p.bag[source].count==1&&!containers[station_idx].bag[0].count);
 set_inventory(0);vf_state(&state);char prompt[180];state.target=1;snprintf(state.target_name,sizeof(state.target_name),"door");assert(hud_interaction(prompt,sizeof(prompt))&&strstr(prompt,"Открыть / закрыть"));
 assert(vf_close(msg));zone=0;
 new42();assert(strcmp(first,save_path)&&bag_count("door")==0);assert(vf_close(msg));zone=0;world_menu();assert(world_count==2&&world_entries[0].balanced&&world_entries[1].balanced);
 int old=-1;for(int i=0;i<world_count;i++)if(!strcmp(first,world_entries[i].path))old=i;assert(old>=0);
 menu_click(230,244+old*31);assert(zone==1&&bag_count("door")==2);assert(vf_close(msg));
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 puts("Native user flow: title/new world same seed independently, local console, 256 Russian scalars, workbench door in recipe UI, shift-drag split, chest both directions, recipe preview, interaction hint, old world reopened.");
}
