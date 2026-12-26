#include "solo.c"
#include <assert.h>

static void wait_water(void){
 for(int i=0;i<250&&wet_count;i++)tick_water(.25);
 assert(!wet_count);
}
static void clear_region(int ym,int yM){
 for(int x=-9;x<=9;x++)for(int z=-9;z<=9;z++)
  for(int y=ym;y<=yM;y++)assert(put(x,y,z,AIR));
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];
 assert(vf_open_seed(argv[1],7,msg));clear_region(39,47);
 for(int x=-9;x<=9;x++)for(int z=-9;z<=9;z++)assert(put(x,39,z,STONE));
 p.x=.5;p.y=40.001;p.z=.5;p.eye=1.62;last.slot=0;last.yaw=0;last.pitch=0;
 p.bag[0]=(VFStack){"bucket",1,0};assert(put(0,41,3,WATER));assert(put(0,41,2,STONE));
 assert(!vf_action(VA_USE,NULL,0,0,msg));assert(block(0,41,3)==WATER);
 assert(put(0,41,2,AIR));assert(vf_action(VA_USE,NULL,0,0,msg));assert(block(0,41,3)==AIR);
 assert(!strcmp(p.bag[0].id,"water_bucket"));
 assert(put(0,41,3,STONE));assert(vf_action(VA_USE,NULL,0,0,msg));
 assert(block(0,41,2)==WATER&&!strcmp(p.bag[0].id,"bucket")&&p.bag[0].count==1);
 wait_water();assert(block(0,40,2)==38);
 assert(block(-1,40,2)==39&&block(-6,40,2)==44&&block(-7,40,2)==AIR);
 assert(block(-1,41,2)==AIR);
 assert(water_at(-.5,40.4,2.5)&&!water_at(-.5,40.9,2.5));
 assert(!solid_at(-1,40,2));
 assert(store(p.bag,"bucket",1));assert(p.bag[0].count==1&&p.bag[1].count==1);
 assert(!p.bag[1].durability);
 assert(vf_action(VA_USE,NULL,0,0,msg));assert(!strcmp(p.bag[0].id,"water_bucket"));
 assert(vf_close(msg));assert(vf_open_seed(argv[1],7,msg));
 assert(!strcmp(p.bag[0].id,"water_bucket")&&!strcmp(p.bag[1].id,"bucket"));
 assert(block(0,41,2)==AIR);wait_water();
 for(int x=-8;x<=8;x++)for(int z=-8;z<=8;z++)assert(!is_water(block(x,40,z)));
 assert(vf_close(msg));
 puts("OK: bucket occlusion, fill/pour, bounded gravity and falloff, water surface, save and recede.");
}
