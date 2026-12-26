#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include <SDL.h>
#ifdef VF_SETTINGS_TOUCH_TEST
#define __ANDROID__ 1
#endif
#define main vf_settings_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>
static uint32_t sample(void){
 uint32_t n=2166136261u;
 for(int i=0;i<SW*SH;i+=17){n^=frame[i];n*=16777619u;}
 return n;
}
static void tap_logical(int x,int y,float *yaw,float *pitch){
 int xx,yy;float lx,ly;
 SDL_RenderLogicalToWindow(ren,(float)x,(float)y,&xx,&yy);
 SDL_RenderWindowToLogical(ren,xx,yy,&lx,&ly);
 settings_click((int)lx,(int)ly,yaw,pitch);
}
int main(int argc,char **argv){
 assert(argc==3);
 char error[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,error));
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
 SDL_Window *w=SDL_CreateWindow("Settings test",0,0,844,430,SDL_WINDOW_HIDDEN);
 assert(w);ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 assert(SDL_RenderSetLogicalSize(ren,WW,WH)==0);
 assert(SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND)==0);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 snprintf(settings_path,sizeof(settings_path),"%s",argv[2]);
 assert(!settings_read(settings_path));
 float yaw=.65f,pitch=-.12f;
 zone=0;snprintf(save_name,sizeof(save_name),"%s",argv[1]);
 menu_click(240,411);assert(settings_screen&&zone==0);settings_close(&yaw,&pitch);
 menu_click(240,243);assert(!settings_screen&&zone==6);
 menu_key((SDL_KeyboardEvent){.keysym.sym=SDLK_ESCAPE},&(int){1});assert(zone==0);
 menu_key((SDL_KeyboardEvent){.keysym.sym=SDLK_4},&(int){1});assert(settings_screen);
 menu_draw();
 /* Settings title, logical-touch hit areas, and keyboard */
 for(int i=0;i<8;i++)settings_key(SDLK_RIGHT,&yaw,&pitch);
 settings_key(SDLK_DOWN,&yaw,&pitch);settings_key(SDLK_RIGHT,&yaw,&pitch);
 tap_logical(454,236,&yaw,&pitch);tap_logical(454,236,&yaw,&pitch);
 assert(user_settings[NS_FOV]==83&&user_settings[NS_SENS]==11&&user_settings[NS_RANGE]==5);
 if(user_settings[NS_LOW])tap_logical(454,384,&yaw,&pitch);
 tap_logical(130,465,&yaw,&pitch);assert(!settings_screen);
 assert(fabsf(view_half-tanf(83*.00872664625997f))<1e-6f);
 zone=1;vf_state(&state);state.weather=VF_CLEAR;state.actor_count=0;loaded=0;refill();
 assert(active_chunk_radius==5&&settings_radius(0,0)==5);
 world(yaw,pitch);uint32_t wide=sample();assert(view_far==88);
 field_screen_set(1);assert(field_click(290,410)==1&&settings_screen);
 settings_draw();
 const int saved_volume=user_settings[NS_VOLUME];
 tap_logical(503,186,&yaw,&pitch);assert(user_settings[NS_VOLUME]==saved_volume-1);
 tap_logical(863,285,&yaw,&pitch);assert(user_settings[NS_HUD]==1);
 tap_logical(863,236,&yaw,&pitch);assert(user_settings[NS_COORDS]==1);
 tap_logical(863,334,&yaw,&pitch);assert(user_settings[NS_AUTOF]!=NS_DEVICE_JUMP);
 tap_logical(863,384,&yaw,&pitch);assert(user_settings[NS_SHAKE]==0);
 tap_logical(863,139,&yaw,&pitch);assert(user_settings[NS_RES]==150);
 settings_close(&yaw,&pitch);world(yaw,pitch);
 assert(fabsf(view_sample_pixel-view_half/(SH*150/125))<1e-7f);
 settings_open(1);tap_logical(454,384,&yaw,&pitch);assert(user_settings[NS_LOW]);
 tap_logical(130,465,&yaw,&pitch);assert(!settings_screen&&field_screen==1);
 assert(hud_details&&game_volume==saved_volume-1&&autojump!=NS_DEVICE_JUMP);
 refill();assert(active_chunk_radius==1);
 world(yaw,pitch);assert(view_quality==0&&view_far<25&&sample()!=wide);
 int values[NS_COUNT];memcpy(values,user_settings,sizeof(values));
 memset(user_settings,0,sizeof(values));assert(settings_read(settings_path));
 assert(!memcmp(values,user_settings,sizeof(values)));
 int bad[NS_COUNT];assert(!settings_parse("VFSET1 83 11 5 0 2 0 125 55 0 0 0 1\ntrailing",bad));
 assert(!settings_parse("VFSET1 83 11 5 0 2 0 76 55 0 0 0 1\n",bad));
 assert(!settings_parse("VFSET1 83 11 5 0 2 0 125 999 0 0 0 1\n",bad));
 settings_prev_zone=zone;settings_prev_hp=20;settings_pulse(19,.01);assert(settings_shake_power==0);
 user_settings[NS_SHAKE]=1;settings_pulse(16,.01);assert(settings_shake_power>0);
 field_screen_set(0);settings_open(1);
 settings_selected=NS_VIEW;settings_key(SDLK_RIGHT,&yaw,&pitch);settings_key(SDLK_RIGHT,&yaw,&pitch);
 settings_close(&yaw,&pitch);assert(eye_enabled&&!iso_enabled);refill();eye_world(yaw,pitch);assert(eye_ready);
 settings_open(1);settings_selected=NS_VIEW;settings_key(SDLK_RIGHT,&yaw,&pitch);
 settings_close(&yaw,&pitch);assert(!eye_enabled&&iso_enabled);refill();iso_world(yaw);assert(iso_ready);
 settings_open(1);tap_logical(780,466,&yaw,&pitch);settings_close(&yaw,&pitch);
 assert(!eye_enabled&&!iso_enabled&&user_settings[NS_FOV]==75&&user_settings[NS_RANGE]==3);
 settings_open(1);user_settings[NS_GRAPHICS]=2;tap_logical(454,334,&yaw,&pitch);
 assert(user_settings[NS_GRAPHICS]==3);char quality_name[48];assert(!strcmp(settings_value(NS_GRAPHICS,quality_name),"Кино (Ultra)"));
 tap_logical(454,334,&yaw,&pitch);assert(user_settings[NS_GRAPHICS]==0);
 tap_logical(90,334,&yaw,&pitch);assert(user_settings[NS_GRAPHICS]==3);settings_close(&yaw,&pitch);
 assert(settings_read(settings_path)&&user_settings[NS_GRAPHICS]==3);
 render_workers_shutdown();
 assert(vf_close(error));SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 puts("Settings title/pause, keyboard/tap, world rendering/FOV/range/eye/isometry, HUD/volume/auto-jump, shake, reset and validated sidecar OK.");
 return 0;
}
