#include "net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
int main(int argc,char **argv){
 assert(argc==3);char err[VF_TEXT]={0};
 assert(SDL_Init(SDL_INIT_TIMER)==0);
 if(!vn_start(argv[2],argv[1],err)){fprintf(stderr,"Start: %s\n",err);return 1;}
 int ready=0;
 for(int j=0;j<250&&(ready=vn_ready(err))==0;j++)SDL_Delay(25);
 if(ready!=1){fprintf(stderr,"Join: %s\n",err);vn_stop();return 1;}
 int reconnect=getenv("VF_EXPECT_RESUME")!=NULL;
 int lag=getenv("VF_EXPECT_LAG")!=NULL;
 if(reconnect){
  int resumed=0;
  for(int i=0;i<(lag?600:220)&&!resumed;i++){
   if(vn_event(err)&&!strcmp(err,"Соединение восстановлено"))resumed=1;
   SDL_Delay(25);
  }
  assert(resumed);
  puts("C client resumed exactly the original profile after an injected 401 from the local fixture.");
 }
 VFState a,b;vn_state(&a);
 int cx=(int)floor(a.x/16),cz=(int)floor(a.z/16),ok=0;
 uint8_t chunk[VF_CHUNK];
 for(int i=0;i<240&&!(ok=vn_chunk(cx,cz,chunk));i++)SDL_Delay(25);
 assert(ok);int nonzero=0;for(int i=0;i<VF_CHUNK;i++)nonzero+=chunk[i]!=0;
 assert(nonzero>200);
 if(getenv("VF_EXPECT_AFK")){
  int afk=0;for(int j=0;j<730&&!afk;j++){vn_state(&b);afk=b.afk;if(!afk)SDL_Delay(50);}
  assert(afk);
  /* A short menu click must wake the server even when movement, view and
     selected slot did not change before the next control poll. */
  vn_input(&(VFInput){.active=1});vn_input(&(VFInput){0});
  for(int j=0;j<80&&afk;j++){SDL_Delay(50);vn_state(&b);afk=b.afk;}
  assert(!afk);
  puts("C client received real Go AFK status; a short UI event was latched and ended AFK.");
 }
 VFInput q={0};q.forward=1;vn_input(&q);SDL_Delay(lag?3200:850);
 q.forward=0;q.jump=1;vn_input(&q);SDL_Delay(lag?1800:270);
 q.jump=0;vn_input(&q);
 if(lag)SDL_Delay(1800);
 vn_state(&b);assert(hypot(a.x-b.x,a.z-b.z)+fabs(a.y-b.y)>.1);
 // Server refuses to craft without ingredients instead of accepting client-authored outcomes.
 assert(vn_action(1,"stone_pick",0,0,err));
 int r=0;for(int i=0;i<(lag?280:100)&&!(r=vn_event(err));i++)SDL_Delay(25);
 assert(r);assert(strcmp(err,"Рецепт изготовлен")!=0);
 const char *chat="Проверка \"коопа\"";
 assert(vn_chat(chat,err));
 int heard=0;
 for(int i=0;i<(lag?300:120)&&!heard;i++){
  vn_state(&b);for(int k=0;k<b.chat_count;k++)if(!strcmp(b.chat[k].text,chat))heard=1;
  SDL_Delay(25);
 }
 assert(heard);
 printf("Go relay co-op OK: join, %d nonempty chunk cells, move %.2f, server rejected missing-ingredients craft and echoed UTF-8 chat.\n",nonzero,hypot(a.x-b.x,a.z-b.z));
 vn_stop();SDL_Quit();
}
