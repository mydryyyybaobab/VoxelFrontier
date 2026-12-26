/* Native default Balance, black-box real inputs only. No grants, no console,
 * no state writes/teleports, no synthetic blocks. Shared helpers are public
 * API calls used in the historical natural survival regression. */
#define main prior_classic_survival
#include "clean-modern-survival.c"
#undef main
static int logs(void){return total("log")+total("birch_log")+total("spruce_log")+total("acacia_log")+total("cherry_log");}
static int trunk(int id){return id==4||id==20||id==22||id==24||id==68;}
static void idle(int n){for(int i=0;i<n;i++)tick((VFInput){.active=1});}
static int ground(int x,int z){for(int y=59;y>=1;y--){int b=at(x,y,z);if((b==1||b==2||b==3||b==6||b==7||b==8||b==17||b==27)&&at(x,y+1,z)==0&&at(x,y+2,z)==0)return y;}return -1;}
static void cut(int x,int y,int z,const char *pick){int b=at(x,y,z);if(!b)return;demand(b!=16&&!(b>=38&&b<=44)&&b!=59,"safe dry route");int tool=b==3||(b>=9&&b<=13)||b==29?slot(pick):0;mine(x,y,z,b,tool,b==3?"stone":b==10?"iron":b==9?"coal":"earth");}
#ifndef BALANCED_NATURAL_ENTRY
#define BALANCED_NATURAL_ENTRY main
#endif
int BALANCED_NATURAL_ENTRY(int argc,char **argv){
 demand(argc==2,"ordinary disposable base path");char name[2048];demand(vf_create_world(argv[1],6042,name,sizeof name,msg),"new Balance world");refresh();
 assert(s.seed==6042&&s.world_gen==2&&s.deaths==0&&logs()==0);printf("Balanced spawn %.2f %.2f %.2f\n",s.x,s.y,s.z);fflush(stdout);
 int wood_y=0;for(int y=1;y<60;y++)if(trunk(at(1,y,-2))){wood_y=y;break;}demand(wood_y>0,"natural tree near spawn");
 step_to(1.5,-.5,"walk to natural tree");
 for(int y=wood_y;y<wood_y+4;y++){int b=at(1,y,-2);demand(trunk(b),"four natural logs");mine(1,y,-2,b,0,"logs");idle(80);}
 if(logs()<4){step_to(1.5,-1.3,"approach fallen wood");}
 idle(120);demand(logs()>=4,"earned four logs");
 craft("planks",4);craft("stick",1);craft("workbench",1);
 step_to(1.5,.5,"walk to workshop");int bench_ground=ground(1,1);demand(bench_ground>=21,"natural bench foundation");
 use(slot("workbench"),1.5,bench_ground+.8,1.5,"place workbench");demand(at(1,bench_ground+1,1)==15,"bench placed");
 use(0,1.5,bench_ground+1.5,1.5,"open bench");demand(s.workbench,"bench opened");craft("wood_pick",1);craft("door",1);demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close bench");
 step_to(.5,.5,"go around bench");step_to(.5,2.5,"go south around bench");step_to(1.5,2.5,"approach staircase");int initial=(int)floor(s.y);
 int steps=0;for(int x=2;x<=8;x++){
  int low=initial-(x-1);for(int y=low+2;y>=low;y--)cut(x,y,2,"wood_pick");
  demand(at(x,low-1,2)>0,"natural staircase footing");step_to(x+.5,2.5,"walk down stair");
  printf("stair %d reached %.2f %.2f %.2f\n",x,s.x,s.y,s.z);fflush(stdout);steps++;if(total("cobble")>=3&&steps>=4)break;
 }
 idle(100);demand(total("cobble")>=3,"earned stone for stone pick");
 for(int x=steps;x>=1;x--)step_to(x+.5,2.5,"walk back upstairs");
 use(0,1.5,bench_ground+1.5,1.5,"open crafted bench again");demand(s.workbench,"bench accessible");craft("stone_pick",1);demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close bench after stone pick");
 demand(total("stone_pick")==1&&s.deaths==0,"natural stone pick/no deaths");
 int cobble=total("cobble"),door=total("door");demand(vf_close(msg)&&vf_open_existing(name,msg),"save/reopen balanced world");refresh();demand(total("stone_pick")==1&&total("cobble")==cobble&&total("door")==door&&s.deaths==0,"natural milestone persisted");
 printf("PASS: Balance natural logs -> boards/sticks/bench -> wood pick -> earned stone -> stone pick + doors, %u actual game input frames, no deaths, reloaded.\n",frames);fflush(stdout);demand(vf_close(msg),"close world");return 0;
}
