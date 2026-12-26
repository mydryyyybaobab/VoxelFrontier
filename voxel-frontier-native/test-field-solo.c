#include "solo.c"
#include <assert.h>
static int qty(const char *name){int n=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,name))n+=p.bag[i].count;return n;}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open_seed(argv[1],184763,msg));
 int day=field_solo_day();assert(day==1);
 VFField d;vf_state(&(VFState){0});d=field_solo_view();
 assert(d.board[0].id==VF_F_TIMBER&&d.board[2].id==VF_F_GARDEN&&!d.active.id);
 assert(!vf_action(VA_FIELD_ACCEPT,"stone",0,0,msg));
 assert(vf_action(VA_FIELD_ACCEPT,"timber",0,0,msg));
 int counted=0,preset=field_solo.count;
 for(int x=-200;x<200&&!counted;x++)for(int z=-200;z<200&&!counted;z++){
  int y=terr(x,z)+1,b=block(x,y,z);
  if(b!=4&&b!=20&&b!=22&&b!=24&&b!=68)continue;
  field_solo_mined(b,x,y,z,0);assert(field_solo.count==preset);
  field_solo_mined(b,x,y,z,1);
  counted=field_solo.count!=preset;
 }
 assert(counted);
 assert(!vf_action(VA_FIELD_CLAIM,"timber",0,0,msg));
 assert(vf_close(msg));assert(vf_open_seed(argv[1],184763,msg));assert(field_solo_view().active.count==1);
 assert(vf_action(VA_FIELD_CANCEL,"timber",0,0,msg)&&!field_solo_view().active.id);
 assert(vf_action(VA_FIELD_ACCEPT,"garden",0,0,msg));
 field_solo_site(VF_F_GARDEN,-6,29,7);field_solo_site(VF_F_GARDEN,-6,29,7);
 field_solo_site(VF_F_GARDEN,-6,29,8);assert(field_solo_count()==2);
 field_solo_site(VF_F_GARDEN,-7,29,8);
 assert(vf_action(VA_FIELD_CLAIM,"garden",0,0,msg));assert(qty("bandage")==1);
 assert(!vf_action(VA_FIELD_ACCEPT,"scout",0,0,msg));
 p.time=601.;assert(field_solo_view().board[2].id==VF_F_TORCHES);
 assert(vf_action(VA_FIELD_ACCEPT,"torches",0,0,msg));
 for(int i=0;i<3;i++){assert(put(-6,29,7+i,45));field_solo_site(VF_F_TORCHES,-6,29,7+i);}
 assert(put(-6,29,7,0));assert(field_solo_count()==2&&!vf_action(VA_FIELD_CLAIM,"torches",0,0,msg));
 assert(put(-6,29,8,0));assert(put(-6,29,10,45));field_solo_site(VF_F_TORCHES,-6,29,10);
 assert(put(-6,29,11,45));field_solo_site(VF_F_TORCHES,-6,29,11);
 assert(vf_action(VA_FIELD_CLAIM,"torches",0,0,msg)&&qty("bandage")==1); /* Same one-shot supply group. */
 assert(vf_close(msg));assert(vf_open_seed(argv[1],184763,msg));
 d=field_solo_view();assert(d.marks==2&&d.claimed&&d.day==2&&!d.active.id);
 assert(vf_close(msg));
 puts("Field solo: day parity, natural-only mining, distinct sites, torch survival, one-time rewards and reload passed");
}
