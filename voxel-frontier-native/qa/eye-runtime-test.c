#define main vf_ui_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];
 assert(vf_open_parity_seed(argv[1],184763,msg));
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *w=SDL_CreateWindow("Eye parity",0,0,960,540,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 zone=1;vf_state(&state);refill();
 float yaw=.1f,pitch=-.15f;eye_switch(&yaw,&pitch);assert(eye_enabled&&!iso_enabled);
 eye_world(yaw,pitch);assert(eye_ready);draw();
 int visible=0,sky_count=0;for(int i=0;i<SW*SH;i++){visible+=isfinite(depth[i]);sky_count+=!isfinite(depth[i]);}
 assert(visible>1000&&sky_count>100);
 uint32_t sampled=frame[SW*(SH-1)/2+SW/2];assert(sampled>>24);
 iso_switch(&yaw,&pitch);assert(iso_enabled&&!eye_enabled);iso_world(yaw);draw();
 eye_switch(&yaw,&pitch);assert(eye_enabled&&!iso_enabled);eye_world(yaw,pitch);draw();
 eye_switch(&yaw,&pitch);assert(!eye_enabled&&!iso_enabled);world(yaw,pitch);draw();
 uint64_t begin=SDL_GetPerformanceCounter();
 for(int i=0;i<10;i++)world(yaw,pitch);
 double normal=1000.*(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency()/10;
 fast_3d=1;begin=SDL_GetPerformanceCounter();
 for(int i=0;i<10;i++)world(yaw,pitch);
 double low=1000.*(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency()/10;
 draw();int changes=0;for(int i=1;i<SW*SH;i++)changes+=frame[i]!=frame[i-1];
 assert(changes>1000);
 printf("Optional low-resolution 3D %.2f ms/frame vs %.2f ms/frame normal; scene still renders.\n",low,normal);
 assert(vf_close(msg));
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 printf("Fresh terrain SDL render modes: 2D sky/terrain %d/%d, 2.5D and 3D switching passed.\n",sky_count,visible);
}
