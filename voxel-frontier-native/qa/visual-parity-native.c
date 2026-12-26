#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define main vf_visual_unused_app
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
static void vf_screenshot(const char *name){
 SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,WW,WH,32,SDL_PIXELFORMAT_ARGB8888);
 assert(surface&&SDL_RenderReadPixels(ren,NULL,surface->format->format,surface->pixels,surface->pitch)==0);
 assert(SDL_SaveBMP(surface,name)==0);
 SDL_FreeSurface(surface);
}
int main(int argc,char **argv){
 assert(argc==4);
 char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *w=SDL_CreateWindow("Isolated visual comparison",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 assert(SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND)==0);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 p.time=150;
 zone=1;vf_state(&state);state.weather=VF_CLEAR;state.actor_count=0;state.target=0;refill();
 world(.65f,-.12f);
 assert(SDL_UpdateTexture(screen_tex,NULL,frame,SW*sizeof(uint32_t))==0);
 assert(SDL_RenderCopy(ren,screen_tex,NULL,NULL)==0);
 vf_screenshot(argv[2]);
 draw();vf_screenshot(argv[3]);
 printf("{\"seed\":184763,\"x\":%.17g,\"y\":%.17g,\"z\":%.17g,\"yaw\":%.17g,\"pitch\":%.17g,\"time\":150,\"width\":%d,\"height\":%d}\n",
 p.x,p.y,p.z,(double).65f,(double)-.12f,WW,WH);
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();assert(vf_close(msg));return 0;
}
