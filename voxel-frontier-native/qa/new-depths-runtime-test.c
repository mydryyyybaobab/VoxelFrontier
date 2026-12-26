#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT]={0};assert(vf_open_parity_seed(argv[1],184763,msg));
 hit.x=(int)p.x;hit.y=(int)p.y;hit.z=(int)p.z;last.yaw=.75;
 assert(depths_use(D_GATE,msg)&&in_depths()&&fabs(p.x-4112.5)<.00001);
 BTPos altar=nd_altar((LDWorld){p.seed,0});
 NDVec stand={0};
 for(int dz=-2;dz<=2&&!stand.x;dz++)for(int dx=-2;dx<=2&&!stand.x;dx++){
  NDVec q=nd_center((BTPos){altar.x+dx,altar.y,altar.z+dz});
  if(!nd_runtime_box(NULL,q,.29,1.8)&&nd_can_wake((LDWorld){p.seed,0},&(NDProgress){.visited=1,.ready=1},q,3))stand=q;
 }
 assert(stand.x);p.x=stand.x;p.y=stand.y;p.z=stand.z;hit.x=altar.x;hit.y=altar.y;hit.z=altar.z;
 assert(!depths_use(D_ALTAR,msg));
 assert(loot_item("ember_core",1)&&loot_item("bone_shard",1)&&loot_item("basalt_seal",1));
 assert(depths_use(D_ALTAR,msg)&&nd_progress.ready);
 nd_runtime_tick(.05);Creature *m=mobs+MOB_LIMIT-1;assert(m->alive&&m->kind==16);
 nd_runtime_defeat(16);m->alive=0;
 assert(nd_progress.defeated&&drop_count==1&&depths_use(D_ALTAR,msg)&&depths.prize);
 assert(vf_close(msg)&&vf_open_parity_seed(argv[1],0,msg)&&nd_progress.reward&&nd_progress.defeated);
 assert(in_depths()&&depths.prize&&nd_progress.has_back);
 hit.x=4110;hit.y=30;hit.z=0;assert(depths_use(D_GATE,msg)&&!in_depths());
 assert(vf_close(msg));puts("Native V8 Depths: arrival, seals, encounter, reward, reopen, safe exit.");
}
