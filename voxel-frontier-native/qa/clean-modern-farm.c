/* Continuation of clean-modern-fishing.c's saved seed 23; obtain the save
 * with that test first, then pass its actual "<base>.23" path to this test. */
#define main vf_saved_survival_test_main
#include "clean-modern-survival.c"
#undef main
static int soil_standing(int x,int z){
 for(int y=35;y>=19;y--){
  int b=at(x,y,z);
  if(b==1||b==2)return !at(x,y+1,z)&&!at(x,y+2,z)?y:0;
  if(b==4||b==6||b==3||b==16||b==17)return 0;
 }
 return 0;
}
static void wait_active(int count){for(int i=0;i<count;i++)tick((VFInput){.active=1});}
int main(int argc,char **argv){
 demand(argc==2,"disposable seed-23 catch save path required");
 demand(vf_open_existing(argv[1],msg),"open earned fishing save");refresh();
 demand(s.seed==23&&s.world_gen==2&&total("fishing_rod")==1&&total("raw_fish")==1&&!s.deaths,"verified fishing provenance");
 /* The beach itself is sand. Walk back to the established home from
    the first naturally dry rising area north-east of the water. */
 static const int home[][2]={{34,-47},{35,-47},{36,-47},{37,-47},{38,-47},{39,-47},{40,-47},
  {41,-47},{42,-47},{43,-47},{44,-47},{45,-47},{46,-47},{46,-48},{46,-49},{46,-50},{46,-51},{46,-52},{46,-53},{46,-54}};
 for(unsigned i=0;i<sizeof(home)/sizeof(*home);i++)step_to(home[i][0]+.5,home[i][1]+.5,"walk from natural sea to grass farm plot");
 int patch_x=46,patch_z=-53,patch_y=soil_standing(patch_x,patch_z);
 demand(patch_y>0&&at(patch_x,patch_y,patch_z)==1,"undisturbed green farm plot");
 /* Collect real wheat-seed drops from several adjacent grass cells.
    Do not replace the ground, and never actually grant seeds. */
 for(int z=-54;z>=-58&&!total("wheat_seeds");z--)for(int x=43;x<=45&&!total("wheat_seeds");x++){
  int y=soil_standing(x,z);
  if(!y||at(x,y,z)!=1||hypot(s.x-x-.5,s.z-z-.5)>3.5)continue;
  mine(x,y,z,1,0,"grass");step_to(x+.5,z+.5,"collect seed drop from grass");wait_active(70);
 }
 demand(total("wheat_seeds")>=1,"at least one physically collected seed");
 step_to(46.5,-53.9,"approach natural soil");
 int seeds=total("wheat_seeds");
 use(slot("wheat_seeds"),patch_x+.5,patch_y+.98,patch_z+.5,"plant earned seed");
 demand(total("wheat_seeds")==seeds-1&&at(patch_x,patch_y+1,patch_z)==35,"young wheat planted");
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"reload growing crop");refresh();
 demand(at(patch_x,patch_y+1,patch_z)==35,"young crop persisted");
 wait_active(5475);
 demand(at(patch_x,patch_y+1,patch_z)==30,"mature naturally after 90 seconds");
 mine(patch_x,patch_y+1,patch_z,30,0,"wheat");
 step_to(patch_x+.5,patch_z+.5,"pick up mature wheat");wait_active(100);
 demand(total("wheat")==2&&total("wheat_seeds")>=2&&!s.deaths,"harvest actual wheat and seeds");
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"reload harvested wheat");refresh();
 demand(total("wheat")==2&&total("wheat_seeds")>=2,"harvest preserved");
 printf("PASS: planted earned seed, reload, actual maturation, harvested and recovered wheat; %u real inputs.\n",frames);
 demand(vf_close(msg),"close farm save");
}
