#include "../solo.c"
#include <assert.h>
static char msg[VF_TEXT];
static void run(const char *s){if(!vf_command(s,msg)){fprintf(stderr,"%s : %s\n",s,msg);abort();}}
static void reject(const char *s){if(vf_command(s,msg)||!*msg){fprintf(stderr,"Accepted invalid: %s\n",s);abort();}}
static int total(const char *id){int n=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,id))n+=p.bag[i].count;return n;}
int main(int argc,char **argv){
 assert(argc==2);reject("/seed");assert(vf_open_parity_seed(argv[1],184763,msg));
 run("/seed");assert(strstr(msg,"184763"));run("/help");assert(strstr(msg,"/locate")&&strstr(msg,"/depths"));
 run("/locate village");assert(strstr(msg,"Деревня"));run("/locate station");assert(strstr(msg,"обсерватория"));run("/locate camp");assert(strstr(msg,"Лагерь"));
 char long_cmd[258];memset(long_cmd,'a',257);long_cmd[257]=0;reject(long_cmd);
 const char *bad[]={"/","give stone","/seed extra","/time NaN","/time INF","/time 0x1p5","/time -1","/time 600","/time 1e","/tp 2048 60 0","/tp 1e999 60 0","/tp ~ 65 ~","/tp ~x ~ ~","/tp 1 1","/give stone 2e1","/give stone -1","/give stone 65","/give unknown","/give stone 1 extra","/setblock 1 50 2 bad","/setblock 1 50 2 furnace","/setblock 1 50 2 door","/summon cow","/clear items","/depths return","/time\tday"};
 for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++)reject(bad[i]);
 p.time=420;
 assert(add_drop((VFStack){.id="stick",.count=1},.5,60,.5,0));drops[0].born=413.75;
 cast.active=1;cast.at=430;
 run("/time 0");assert(p.time==0&&cast.at==10&&drops[0].born==-6.25);
 assert(vf_close(msg)&&vf_open_parity_seed(argv[1],0,msg));assert(drop_count==1&&drops[0].born==-6.25);
 run("/time day");assert(p.time==90);run("/time night");assert(p.time==420);
 run("/tp .5 60 .5");run("/tp ~1 ~ ~-1");assert(p.x==1.5&&p.y==60&&p.z==-.5);
 run("/setblock 2 59 0 stone");assert(block(2,59,0)==STONE);
 reject("/tp 2.5 59 .5");reject("/setblock ~ ~ ~ stone");run("/setblock 2 59 0 air");assert(block(2,59,0)==AIR);
 run("/setblock 2 59 0 chest");assert(block(2,59,0)==CHEST);
 int c=ensure_container(2,59,0,CHEST);assert(c>=0);containers[c].bag[0]=(VFStack){"coal",5,0};
 reject("/setblock 2 59 0 air");assert(containers[c].bag[0].count==5);
 run("/give door 2");run("/give stone +64");assert(total("door")==2&&total("stone")==64);
 for(int i=0;i<VF_SLOTS;i++)p.bag[i]=(VFStack){"stone",64,0};
 reject("/give apple 1");assert(!total("apple")&&total("stone")==VF_SLOTS*64);
 p.y=60;run("/summon sheep");assert(mobs[3].kind==MOB_SHEEP&&mobs[3].hp==10);run("/clear mobs");assert(!mobs[3].alive);
 p.x=4112.5;p.y=30.01;p.z=.5;nd_progress=(NDProgress){.visited=1};run("/depths return");assert(!in_depths());
 assert(vf_close(msg));puts("Offline console API passed: read, locate, time, teleport, grant, destructive guards, spawn/clear, Depths return and malformed inputs.");
}
