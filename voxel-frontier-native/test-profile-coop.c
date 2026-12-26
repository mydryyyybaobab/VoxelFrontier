#include "net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int wait_ready(char *msg){
 for(int i=0;i<450;i++){int ready=vn_ready(msg);if(ready)return ready;SDL_Delay(25);}
 return 0;
}
int main(int argc,char **argv){
 assert(argc==3);assert(SDL_Init(SDL_INIT_TIMER)==0);
 char err[VF_TEXT]={0},a[49],b[49];const char *name="Искра_native";
 assert(!vn_start_named(argv[2],argv[1],"invalid\"name",NULL,err));
 assert(vn_start_named(argv[2],argv[1],name,NULL,err));assert(wait_ready(err)==1);
 assert(vn_profile(a));vn_stop();
 assert(vn_start_named(argv[2],argv[1],name,a,err));assert(wait_ready(err)==1);
 assert(vn_profile(b)&&!strcmp(a,b));vn_stop();SDL_Quit();
 puts("Native Unicode name and explicit profile reuse retain the same Go player in a fresh client instance.");
}
