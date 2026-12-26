#include "../solo.c"
#include <assert.h>
static int doors(void){int total=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,"door"))total+=p.bag[i].count;return total;}
static int door_drops(void){int total=0;for(int i=0;i<drop_count;i++)if(!strcmp(drops[i].item.id,"door"))total+=drops[i].item.count;return total;}
static int door_slot(void){for(int i=0;i<9;i++)if(!strcmp(p.bag[i].id,"door"))return i;return -1;}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};assert(vf_open_parity_seed(argv[1],184763,msg));
 memset(mobs,0,sizeof(mobs));
 for(int x=-2;x<=3;x++)for(int z=-2;z<=5;z++){
  assert(put(x,44,z,STONE));for(int y=45;y<=50;y++)assert(put(x,y,z,AIR));
 }
 p.x=.5;p.y=45.01;p.z=.5;p.eye=1.62;
 assert(loot_item("planks",6));
 assert(!vf_action(VA_CRAFT,"door",0,0,msg));
 assert(put(0,45,2,BENCH));
 last.yaw=0;last.pitch=-.38f;
 assert(vf_action(VA_USE,NULL,0,0,msg)&&p.station==VS_BENCH);
 assert(vf_action(VA_CRAFT,"door",0,0,msg)&&doors()==2);
 int slot=door_slot();assert(slot>=0);
 assert(put(0,45,2,AIR));
 last.pitch=-.74f;
 assert(put(0,46,2,STONE));
 assert(!vf_action(VA_USE,NULL,slot,0,msg)&&doors()==2&&block(0,45,2)==AIR&&block(0,46,2)==STONE);
 assert(put(0,46,2,AIR));
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&doors()==1);
 assert(block(0,45,2)==DOOR_X&&block(0,46,2)==DOOR_X+4);
 assert(collision(.5,45.01,2.1,1.8));
 last.pitch=0;
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&block(0,45,2)==DOOR_OPEN_X&&block(0,46,2)==DOOR_OPEN_X+4);
 assert(!collision(.5,45.01,2.1,1.8));
 assert(vf_close(msg)&&vf_open_parity_seed(argv[1],131,msg));
 assert(block(0,45,2)==DOOR_OPEN_X&&block(0,46,2)==DOOR_OPEN_X+4&&doors()==1);
 p.x=2.5;p.y=45.01;p.z=2.5;p.eye=1.62;last.yaw=-1.5707963267948966f;last.pitch=0;
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&block(0,45,2)==DOOR_X&&block(0,46,2)==DOOR_X+4);
 p.x=.5;p.z=.5;last.yaw=0;last.pitch=0;last.attack=1;last.slot=slot;
 for(int i=0;i<200&&block(0,46,2)!=AIR;i++){aim();strike(.05);}
 assert(block(0,45,2)==AIR&&block(0,46,2)==AIR&&door_drops()==1);
 last.pitch=-.74f;
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&doors()==0);
 assert(put(0,44,2,AIR)&&block(0,45,2)==AIR&&block(0,46,2)==AIR&&door_drops()==2);
 /* At least one half is fixed at this modern Depths entrance boundary.
    Reject atomically: the lower cell and its edit index must stay unchanged. */
 int lo=block(4110,28,0),hi=block(4110,29,0);unsigned edits=edit_count;
 assert(!put_door_pair(4110,28,0,DOOR_X));
 assert(block(4110,28,0)==lo&&block(4110,29,0)==hi&&edits==edit_count);
 unsigned saved=edit_count;edit_count=EDITMAX-1;
 lo=block(1,60,1);hi=block(1,61,1);
 assert(!put_door_pair(1,60,1,DOOR_X)&&block(1,60,1)==lo&&block(1,61,1)==hi);
 edit_count=saved;
 assert(vf_close(msg));puts("Door API: workbench craft, place/reject, collision, toggle through upper panel, reload, mine both, support drop, atomic failure.");
}
