#include "../solo.c"
#include <assert.h>
static int give_slot(const char *id,int amount){
 for(int i=0;i<9;i++)if(!p.bag[i].count){
  snprintf(p.bag[i].id,sizeof(p.bag[i].id),"%s",id);
  p.bag[i].count=amount;p.bag[i].durability=item_life(id);return i;
 }
 assert(0);return 0;
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));
 for(int x=-3;x<=3;x++)for(int z=-2;z<=6;z++){
  assert(put(x,44,z,STONE));for(int y=45;y<=50;y++)assert(put(x,y,z,AIR));
 }
 p.x=p.z=.5;p.y=45.01;p.hp=18;p.food=10;p.eye=1.62;last.pitch=1.5f;last.yaw=0;
 next_spawn=1e10;memset(p.bag,0,sizeof(p.bag));
 int slot=give_slot("cooked_meat",1);
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&p.food==18&&p.hp==19);
 slot=give_slot("potato",1);assert(vf_action(VA_USE,NULL,slot,0,msg)&&p.food==20&&p.hp==19);
 slot=give_slot("apple",1);assert(vf_action(VA_USE,NULL,slot,0,msg)&&p.food==20&&p.hp==20);
 slot=give_slot("raw_fish",1);assert(!vf_action(VA_USE,NULL,slot,0,msg)&&p.bag[slot].count==1);
 memset(p.bag,0,sizeof(p.bag));
 assert(put(0,44,2,2));slot=give_slot("wheat_seeds",2);last.pitch=-.78f;
 aim();assert(hit.x==0&&hit.z==2&&hit.y==44&&hit.side_y==45);
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&block(0,45,2)==35);
 int i=crop_index(0,45,2);assert(i>=0&&fabs(crops[i].grows-p.time-90)<1e-8);
 p.time+=89;next_farm=0;farm_tick();assert(block(0,45,2)==35);
 p.time+=2;next_farm=0;farm_tick();assert(block(0,45,2)==30&&crop_index(0,45,2)<0);
 assert(put(0,45,2,AIR)&&put(0,45,2,shape_code(0,0)));
 slot=give_slot("stone_slab",2);last.pitch=-.49f;aim();
 assert(hit.x==0&&hit.y==45&&hit.z==2&&hit.side_y==46);
 assert(vf_action(VA_USE,NULL,slot,0,msg)&&block(0,45,2)==shape_code(0,2));
 assert(put(-1,45,2,CHEST)&&put(1,45,2,CHEST)&&allow_chest(0,45,2));
 assert(open_container(-1,45,2,CHEST,msg));VFState s;vf_state(&s);assert(s.storage_count==27);
 assert(put(0,45,2,AIR));
 assert(!parity_piece_blocked(DOOR_X,3,45,2));
 p.x=3.5;p.y=45.01;p.z=2.10;assert(parity_piece_blocked(DOOR_X,3,45,2));
 p.x=p.z=.5;p.y=45.01;
 assert(vf_close(msg)&&vf_open_existing(argv[1],msg)&&p.food==20&&p.hp==20&&vf_close(msg));
 puts("Go-mode use rules: food/heal, 90-second planting, slab inner-face merge, single chest, door collision, saved state.");
}
