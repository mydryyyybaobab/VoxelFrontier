/* Synthetic user world selection test; never opens an actual user's save. */
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);
 char base[2048],a[2048],b[2048],msg[VF_TEXT];snprintf(base,sizeof(base),"%s/frontier-c.txt",argv[1]);
 VFWorldEntry list[8];assert(vf_list_worlds(base,list,8,msg)==0);
 assert(vf_create_world(base,42,a,sizeof(a),msg));
 VFState first;vf_state(&first);assert(first.seed==42&&first.world_gen==2&&first.survival_flags==0);
 int x=(int)floor(first.x),z=(int)floor(first.z);assert(put(x,43,z,8));assert(loot_item("log",5));assert(vf_close(msg));
 assert(vf_create_world(base,42,b,sizeof(b),msg)&&strcmp(a,b));
 VFState second;vf_state(&second);assert(second.seed==first.seed&&second.x==first.x&&second.z==first.z&&second.hp==20&&second.food==20);
 assert(edit_count==0&&second.survival_flags==0);
 for(int i=0;i<VF_SLOTS;i++)assert(!second.bag[i].count);
 assert(vf_close(msg));assert(vf_list_worlds(base,list,8,msg)==2);
 assert(vf_open_existing(a,msg));assert(block(x,43,z)==8&&edit_count==1);vf_state(&first);assert(first.bag[0].count==5);assert(vf_close(msg));
 assert(vf_open_existing(b,msg));assert(edit_count==0);assert(vf_close(msg));
#ifndef _WIN32
 char blocked[2048];snprintf(blocked,sizeof(blocked),"%s/frontier-c.txt.77",argv[1]);
 assert(symlink(a,blocked)==0);assert(vf_create_world(base,77,b,sizeof(b),msg)&&strcmp(b,blocked));assert(vf_close(msg));
 assert(vf_list_worlds(base,list,8,msg)==3); /* link is not selectable */
#endif
 puts("World picker: two fresh worlds with identical seed, independent edits/inventory, safe reopen and link refusal.");
}
