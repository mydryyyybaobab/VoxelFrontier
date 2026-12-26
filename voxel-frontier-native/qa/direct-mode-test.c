#include "../net.h"
#include <assert.h>
#include <SDL.h>
#include <stdio.h>
#include <string.h>
static int wait_ready(char msg[VF_TEXT]){for(int i=0;i<800;i++){int n=vn_ready(msg);if(n)return n;SDL_Delay(20);}return 0;}
int main(int argc,char **argv){
 assert(SDL_Init(SDL_INIT_TIMER)==0);char msg[VF_TEXT]={0},old[49]={0},got[49]={0};int bad=argc>1&&!strcmp(argv[1],"bad");
 if(bad){
  memset(old,'a',48);assert(vn_start_direct("DirectQA",old,msg));assert(wait_ready(msg)==-1);assert(!vn_profile(got));vn_stop();
 }else{
  assert(vn_check_direct(msg)&&wait_ready(msg)==2);vn_stop();
  assert(vn_start_direct("DirectQA",NULL,msg)&&wait_ready(msg)==1&&vn_profile(old));vn_stop();
  assert(vn_start_direct("DirectQA",old,msg)&&wait_ready(msg)==1&&vn_profile(got)&&!strcmp(got,old));vn_stop();
 }
 SDL_Quit();puts("Direct fixture passed.");
}
