#define main native_application_main
#include "../client.c"
#undef main
#include <assert.h>
static uint32_t old[SW*SH];
static size_t changed(void){size_t n=0;for(int i=0;i<SW*SH;i++)if(old[i]!=frame[i])n++;return n;}
int main(void){
 assert(SDL_Init(SDL_INIT_VIDEO)==0);SDL_Window *window=SDL_CreateWindow("combat fixture",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(window);
 ren=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 minx=minz=-32;state=(VFState){.x=.5,.y=35.01,.z=.5,.eye=1.62,.time=90,.hp=20,.food=20,.dimension=1};
 state.actor_count=1;state.actors[0]=(VFActor){.x=.5,.y=35.01,.z=5.5,.type=16,.has_target=1,.target_x=.5,.target_y=36.1,.target_z=.5};
 world(0,-.08f);memcpy(old,frame,sizeof old);
 state.actors[0].cue=VF_CUE_ARROW;world(0,-.08f);assert(changed()>3);
 state.actors[0].cue=0;eye_world(0,-.08f);memcpy(old,frame,sizeof old);
 state.actors[0].cue=VF_CUE_ARROW;eye_world(0,-.08f);assert(changed()>3);
 state.actors[0].cue=0;iso_world(0);memcpy(old,frame,sizeof old);
 state.actors[0].cue=VF_CUE_SLAM;combat_render(&(VFCombatCam){.iso=1},0);assert(changed()>3);
 combat_feedback=(VFCombatFeedback){.hit_until=1.65,.strike_until=1.65,.hit_damage=3,.strike_damage=7.5,.critical=1};
 SDL_SetRenderDrawColor(ren,0,0,0,255);assert(SDL_RenderClear(ren)==0);combat_hud(1);
 uint32_t sample[16];SDL_Rect corner={0,0,4,4};
 assert(SDL_RenderReadPixels(ren,&corner,SDL_PIXELFORMAT_ARGB8888,sample,4*sizeof(uint32_t))==0);
 assert((sample[0]&0x00ff0000)!=0);
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(window);SDL_Quit();
 puts("Combat rendering: real SDL 3D/2D/ISO visible cue pixels and hit flash; no screenshots from user saves.");
}
