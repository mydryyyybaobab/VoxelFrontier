#include "../net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int wait_snapshot(int expected,int roster){
 for(int i=0;i<240;i++){
  VFState s;vn_state(&s);
  int self=0,other=0;
  for(int j=0;j<s.roster_count;j++){
   self|=!strcmp(s.roster[j].name,"NativeRosterQA");
   other|=!strcmp(s.roster[j].name,"OtherRosterQA");
  }
  if(s.pvp==expected&&s.player_count==roster&&s.roster_count==roster&&self&&(roster==1||other))return 1;
  SDL_Delay(25);
 }
 return 0;
}
int main(int argc,char **argv){
 assert(argc==2&&SDL_Init(SDL_INIT_TIMER)==0);
 char msg[VF_TEXT];assert(vn_start_named("LOCALFIXTURE01",argv[1],"NativeRosterQA",NULL,msg));
 int ready=0;for(int i=0;i<240&&!(ready=vn_ready(msg));i++)SDL_Delay(25);
 assert(ready==1);
 assert(wait_snapshot(0,2));
 assert(vn_action(VA_PVP,NULL,1,0,msg));
 assert(wait_snapshot(1,2));
 // The server state, not an optimistic local toggle, must acknowledge both.
 for(int i=0;i<40;i++){if(vn_event(msg))break;SDL_Delay(25);}
 assert(vn_action(VA_PVP,NULL,0,0,msg));
 assert(wait_snapshot(0,2));
 vn_stop();SDL_Quit();
 puts("Real local Go room: roster 2 names, PvP default off, explicit on and off acknowledged.");
}
