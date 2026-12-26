#include "../net.h"
#include <SDL.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
static int amount(const VFState *s,const char *id){int n=0;for(int j=0;j<VF_SLOTS;j++)if(!strcmp(s->bag[j].id,id))n+=s->bag[j].count;return n;}
static uint64_t samples[64],last_serial;static size_t nsamples;
static void observe(VFState *s){VNMotion m;vn_frame(s,&m);
 if(m.serial!=last_serial&&m.rtt_ms&&nsamples<64){last_serial=m.serial;samples[nsamples++]=m.rtt_ms;}
}
static int cmp(const void *a,const void *b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return x<y?-1:x>y?1:0;}
int main(int argc,char **argv){
 assert(argc==2&&SDL_Init(SDL_INIT_TIMER)==0);
 char err[VF_TEXT]={0};assert(vn_start_named("LOCALFIXTURE01",argv[1],"QuestNative",NULL,err));
 int r=0;for(int i=0;i<1000&&!(r=vn_ready(err));i++)SDL_Delay(10);
 if(r!=1){fprintf(stderr,"join failure: %s\n",err);return 1;}
 char original[49],resumed[49];assert(vn_profile(original));
 VFState s={0};observe(&s);assert(s.quest.available);
 vn_input(&(VFInput){.active=1,.yaw=0,.pitch=0,.slot=8});
 assert(vn_action(VA_USE,NULL,8,0,err));
 int found=0;for(int i=0;i<1500&&!found;i++){observe(&s);found=s.quest.offer==8;if(!found)SDL_Delay(10);}
 assert(found&&s.station==VS_TRADE);
 assert(vn_action(VA_QUEST_ACCEPT,NULL,0,0,err));
 assert(!vn_action(VA_QUEST_ACCEPT,NULL,0,0,err)); /* while request in flight */
 int accepted=0;for(int i=0;i<1500&&!accepted;i++){observe(&s);accepted=s.quest.active==8;if(!accepted)SDL_Delay(10);}
 assert(accepted&&s.quest.progress==6);
 int recovered=0;for(int i=0;i<2000&&!recovered;i++){
  observe(&s);if(vn_event(err)&&!strcmp(err,"Соединение восстановлено"))recovered=1;
  if(!recovered)SDL_Delay(10);
 }
 assert(recovered&&vn_profile(resumed)&&!strcmp(original,resumed));
 found=0;for(int i=0;i<1500&&!found;i++){observe(&s);found=s.quest.active==8&&s.quest.offer==8&&s.quest.return_here;if(!found)SDL_Delay(10);}
 assert(found);
 assert(vn_action(VA_QUEST_DELIVER,NULL,0,0,err));
 assert(!vn_action(VA_QUEST_DELIVER,NULL,0,0,err));
 int done=0;for(int i=0;i<1500&&!done;i++){observe(&s);done=s.quest.completed==1&&!s.quest.active&&s.quest.claimed&&amount(&s,"emerald")==3&&amount(&s,"wheat")==6;if(!done)SDL_Delay(10);}
 assert(done);SDL_Delay(1500);observe(&s);
 assert(s.quest.completed==1&&amount(&s,"emerald")==3&&amount(&s,"wheat")==6);
 assert(nsamples>=3);qsort(samples,nsamples,sizeof(samples[0]),cmp);
 printf("Measured C snapshot RTT: median %llu ms, range %llu-%llu ms, %zu samples.\n",(unsigned long long)samples[nsamples/2],(unsigned long long)samples[0],(unsigned long long)samples[nsamples-1],nsamples);
 vn_stop();SDL_Quit();puts("C/Go delayed quest: queued accept survives failed snapshot, same profile resume, lost delivery acknowledgement reconciled without duplicate reward.");
}
