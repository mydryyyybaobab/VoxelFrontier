#include "../net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int wait_result(const char *part){
 char msg[VF_TEXT];
 for(int i=0;i<240;i++){if(vn_event(msg)&&!strncmp(msg,"@chat:",6)&&strstr(msg,part))return 1;SDL_Delay(25);}
 return 0;
}
int main(int argc,char **argv){
 assert(argc==2&&SDL_Init(SDL_INIT_TIMER)==0);
 char msg[VF_TEXT];
 assert(vn_start_named("LOCALFIXTURE01",argv[1],"ChatQA",NULL,msg));
 int ready=0;for(int i=0;i<240&&!(ready=vn_ready(msg));i++)SDL_Delay(25);
 assert(ready==1);
 assert(vn_chat("/seed",msg)&&wait_result("Сид мира:"));
 assert(vn_chat("/give diamond 64",msg)&&wait_result("Нужен токен администратора"));
 VFState st;vn_state(&st);for(int i=0;i<VF_SLOTS;i++)assert(strcmp(st.bag[i].id,"diamond"));
 char ru[VF_CHAT_TEXT];const char *prefix="<>& \"";size_t at=strlen(prefix);memcpy(ru,prefix,at);
 for(int i=0;i<250;i++){ru[at++]=(char)0xd0;ru[at++]=(char)0x96;}ru[at]=0;
 assert(vf_chat_char_count(ru,strlen(ru))==255);
 char too[VF_CHAT_TEXT];memcpy(too,ru,at+1);strcat(too,"xx");
 assert(!vn_chat(too,msg));
 assert(vn_chat(ru,msg));
 int seen=0;for(int i=0;i<240&&!seen;i++){
  VFChat lines[8];int n=vn_chat_history(lines,8,0);
  for(int j=0;j<n;j++)if(!strcmp(lines[j].who,"ChatQA")&&!strcmp(lines[j].text,ru))seen=1;
  SDL_Delay(25);
 }
 assert(seen);
 vn_stop();SDL_Quit();puts("Real Go chat: /seed result, remote admin refusal, UTF-8 255 chars and JSON escaped text round trip, >256 rejected.");
}
