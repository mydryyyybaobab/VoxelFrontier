#include "net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static VFField wait_state(int active,int initial){
 for(int i=0;i<160;i++){
  VFState s;vn_state(&s);
  if(s.field.available&&s.field.active.id==active&&s.field.rev>(unsigned)initial)return s.field;
  SDL_Delay(20);
 }
 return (VFField){0};
}
int main(int argc,char **argv){
 assert(argc==3);
 char m[VF_TEXT]={0};assert(SDL_Init(SDL_INIT_TIMER)==0);
 assert(vn_start(argv[2],argv[1],m));
 int ready=0;
 for(int i=0;i<160&&!(ready=vn_ready(m));i++)SDL_Delay(20);
 if(ready!=1){fprintf(stderr,"%s\n",m);return 1;}
 VFState st={0};for(int i=0;i<160&&!st.field.available;i++){vn_state(&st);SDL_Delay(20);}
 assert(st.field.available&&st.field.day==1&&!st.field.active.id);
 int selected=st.field.board[0].id;
 assert(vn_action(VA_FIELD_ACCEPT,vf_field_id(selected),0,0,m));
 VFField accepted=wait_state(selected,0);assert(accepted.available&&accepted.active.count==0);
 assert(vn_action(VA_FIELD_CLAIM,vf_field_id(selected),0,0,m));
 int rejected=0;
 for(int i=0;i<160&&!rejected;i++){if(vn_event(m)&&!strncmp(m,"@field:",7))rejected=1;SDL_Delay(20);}
 assert(rejected);vn_state(&st);assert(st.field.active.id==selected&&st.field.marks==0);
 assert(vn_action(VA_FIELD_CANCEL,vf_field_id(selected),0,0,m));
 assert(wait_state(0,(int)accepted.rev).available);
 vn_stop();SDL_Quit();
 puts("Field co-op: joined real Go host, accepted, host rejected early claim, canceled, updated revision");
}
