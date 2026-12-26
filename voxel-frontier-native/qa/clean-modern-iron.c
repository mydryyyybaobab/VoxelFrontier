/* Continuation of the black-box seed 39 route, using the same preserved world. */
#define main clean_stone_survival_main
#include "clean-modern-survival.c"
#undef main
static int primitive_slot(const char *id){return slot(id);}
static void clear_at(int x,int y,int z){
 int b=at(x,y,z);if(!b)return;
 demand(b!=16&&(b<38||b>44)&&b!=59,"safe dry staircase (no flood/melt)");
 int tool=b==3||b==9||b==10||b==13?primitive_slot("stone_pick"):0;
 mine(x,y,z,b,tool,b==3?"stone":b==10?"iron":b==9?"coal":"earth");
}
static void carve(int x,int y,int z,int step_down){
 for(int dy=step_down?2:1;dy>=0;dy--)clear_at(x,y+dy,z);
 step_to(x+.5,z+.5,"advance excavated passage");
 demand(s.y>y-.1&&s.y<y+.55,"passage footing");
}
static VFActor *nearest_meat(void){
 VFActor *found=NULL;double best=30;
 for(int i=0;i<s.actor_count;i++)if(s.actors[i].type==2||s.actors[i].type==3){
  VFActor *a=&s.actors[i];double d=hypot(s.x-a->x,s.z-a->z);
  if(d<best&&fabs(s.y-a->y)<2.5){best=d;found=a;}
 }
 return found;
}
static int hunt(void){
 int sword=slot("stone_sword");
 for(int j=0;j<2400;j++){
  if(total("raw_meat"))return 1;
  VFActor *a=nearest_meat();
  if(!a){tick((VFInput){.active=1});continue;}
  double d=hypot(s.x-a->x,s.z-a->z);
  VFInput in=aim(a->x,a->y+.48,a->z,sword);
  in.sprint=d>4;in.auto_jump=1;
  if(d>1.9)in.forward=1.f;
  in.attack=s.actor_target==2||s.actor_target==3;
  tick(in);
 }
 return 0;
}
static void wait_active(int n){for(int i=0;i<n;i++)tick((VFInput){.active=1});}
int main(int argc,char **argv){
 demand(argc==2,"disposable file base");
 if(clean_stone_survival_main(argc,argv))return 1;
 char name[2048];snprintf(name,sizeof name,"%s.39",argv[1]);
 demand(vf_open_existing(name,msg),"reopen prior stone age world");refresh();
 double food=s.food;int before_deaths=s.deaths;
 demand(s.seed==39&&total("stone_pick")==1,"same preserved seed");
 step_to(.5,2.5,"move off doorway");step_to(1.5,2.5,"return to staircase");
 for(int x=2;x<=8;x++)step_to(x+.5,2.5,"walk down original stairs");
 static const int path[][3]={{8,19,3},{7,18,3},{6,17,3},{5,16,3},{4,15,3},{3,14,3},
  {2,13,3},{1,12,3},{1,11,4},{2,10,4},{3,9,4},{4,8,4},{4,7,5},{4,6,6}};
 int len=(int)(sizeof(path)/sizeof(*path));
 /* Deeper branch stays a walkable descending staircase plus a short
    two-high crosscut, not a vertical freefall. */
 for(int i=0;i<len;i++){
  int x=path[i][0],y=path[i][1],z=path[i][2];
  demand(at(x,y-1,z)>0&&at(x,y-1,z)!=16,"inspect footing before each cut");
  carve(x,y,z,i>0);
 }
 demand(at(5,5,6)==10&&at(5,5,7)==10&&at(6,5,6)==10,"natural three-node iron seam");
 static const int cells[][2]={{5,6},{5,7},{6,6}};
 for(int i=0;i<3;i++){
  int x=cells[i][0],z=cells[i][1];
  /* Walk onto the floor immediately before mining, then descend a block
     to collect the ore. Return to the tunnel from each one-block pocket. */
  if(i==1)carve(4,6,7,0);
  if(x==6)step_to(5.5,6.5,"cross previous ore pocket");
  carve(x,6,z,0);
  mine(x,5,z,10,slot("stone_pick"),"iron");
  wait_active(82);
  if(i!=2)step_to(4.5,z+.5,"exit ore pocket");
 }
 wait_active(80);
 demand(total("iron_ore")>=3&&total("cobble")>=8,"physically collected furnace materials and iron");
 step_to(5.5,6.5,"exit last ore pocket");step_to(4.5,6.5,"return to crosscut");
 for(int i=len-2;i>=0;i--)step_to(path[i][0]+.5,path[i][2]+.5,"return up deep staircase");
 for(int x=8;x>=1;x--)step_to(x+.5,2.5,"return up shallow staircase");
 use(0,1.5,24.5,1.5,"workbench for furnace");
 demand(s.workbench,"furnace crafting station");craft("furnace",1);
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close workbench");
 printf("Iron seam and furnace crafted, food %.1f -> %.1f; deaths %d\n",food,s.food,s.deaths);
 demand(s.deaths==before_deaths,"no underground death");
 demand(vf_close(msg)&&vf_open_existing(name,msg),"preserve iron and furnace");refresh();
 demand(total("iron_ore")>=3&&total("furnace")==1,"restored natural iron and furnace");
 step_to(.5,2.5,"leave workshop to gather fuel");step_to(.5,4.5,"walk south at opened door");
 for(int x=1;x<=8;x++)step_to(x+.5,4.5,"walk to second oak");
 for(int y=23;y<=26;y++){
  mine(9,y,5,4,0,"oak");wait_active(70);
 }
 step_to(9.5,4.5,"gather wood");step_to(9.5,5.05,"approach oak drop side");wait_active(95);
 demand(total("log")>=4,"four fuel and supply logs");
 craft("planks",2);craft("stick",1);
 for(int x=8;x>=0;x--)step_to(x+.5,4.5,"carry fuel back to workshop");
 step_to(.5,2.5,"return via hinged door");
 use(slot("furnace"),.5,23.8,1.5,"place furnace on natural ground");
 demand(at(0,24,1)==14,"placed furnace");
 use(0,.5,24.5,1.5,"open furnace");demand(s.station==VS_KILN,"kiln visible");
 demand(vf_action(VA_KILN_PUT,NULL,slot("log"),0,msg),"load two raw logs");
 demand(vf_action(VA_KILN_PUT,NULL,slot("planks"),1,msg),"load boards as fuel");refresh();
 wait_active(1080);
 demand(s.storage[2].count>=2&&!strcmp(s.storage[2].id,"coal"),"charcoal smelt");
 demand(vf_action(VA_KILN_TAKE,NULL,2,0,msg),"take real charcoal");refresh();
 craft("torch",1);demand(total("torch")==4&&total("coal")>=1,"make torches, keep fuel");
 /* Consume the remaining plank fuel first; the fuel slot cannot mix IDs. */
 refresh();if(s.storage[1].count){demand(vf_action(VA_KILN_TAKE,NULL,1,0,msg),"take leftover board fuel");refresh();}
 demand(vf_action(VA_KILN_PUT,NULL,slot("iron_ore"),0,msg),"load collected iron ore");
 demand(vf_action(VA_KILN_PUT,NULL,slot("coal"),1,msg),"add homemade charcoal");refresh();
 wait_active(1490);
 demand(s.storage[2].count>=3&&!strcmp(s.storage[2].id,"iron_ingot"),"smelt three ingots");
 demand(vf_action(VA_KILN_TAKE,NULL,2,0,msg),"take real ingots");refresh();
 use(0,1.5,24.5,1.5,"reopen workbench for iron pick");
 craft("iron_pick",1);demand(total("iron_pick")==1&&s.deaths==0,"iron pick no deaths");
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"exit workbench");
 use(slot("torch"),-.5,23.8,2.5,"place crafted torch");
 demand(at(-1,24,2)==45,"light attached to real floor");
 /* Use actual spawned animals, then the real furnace and food action.
    The meat step does not grant anything, and reports failure if the
    naturally spawned animals cannot be reached in the bounded hunt. */
 use(0,1.5,24.5,1.5,"workbench for hunting sword");craft("stone_sword",1);
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"leave hunting bench");
 printf("Starting hunt: actors %d, hunger %.1f\n",s.actor_count,s.food);
 demand(hunt(),"hunt and collect natural meat");
 printf("Hunt yielded %d meat at %.2f %.2f %.2f\n",total("raw_meat"),s.x,s.y,s.z);
 step_to(4.5,-10.5,"move to return route");
 for(int z=-9;z<=1;z++)step_to(4.5,z+.5,"walk back with meat");
 step_to(3.5,1.5,"approach workshop");step_to(2.5,1.5,"approach east");step_to(2.5,2.5,"avoid workbench");
 step_to(1.5,2.5,"return from east");step_to(.5,2.5,"reach cooking station");
 use(0,.5,24.5,1.5,"open furnace to cook meat");
 int meat=slot("raw_meat");
 demand(vf_action(VA_KILN_PUT,NULL,meat,0,msg),"load naturally gathered meat");
 int fuel=slot("planks");
 demand(vf_action(VA_KILN_PUT,NULL,fuel,1,msg),"add remaining wood boards");refresh();
 wait_active(535);
 demand(s.storage[2].count>=1&&!strcmp(s.storage[2].id,"cooked_meat"),"meat actually cooked");
 demand(vf_action(VA_KILN_TAKE,NULL,2,0,msg),"recover hot meal");refresh();
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close meal furnace");
 step_to(-.5,2.5,"look outward from workshop");
 double before_food=s.food;
 use(slot("cooked_meat"),-.5,25.7,7.5,"eat hot meal");
 demand(s.food>before_food&&s.food==20,"meal replenishes hunger");
 printf("Cooked and ate earned meat, hunger %.1f -> %.1f\n",before_food,s.food);
 demand(vf_close(msg)&&vf_open_existing(name,msg),"reload iron era world");refresh();
 demand(total("iron_pick")==1&&total("torch")==3&&at(-1,24,2)==45&&at(0,24,1)==14&&s.deaths==0,"reloaded fuel/iron milestone");
 printf("PASS: unassisted iron pick and crafted torch saved after %u real input frames, food %.1f, zero deaths.\n",frames,s.food);
 demand(vf_close(msg),"close preserved iron-stage world");
 return 0;
}
