#define main vf_profile_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);SDL_Init(SDL_INIT_EVENTS);
 snprintf(save_name,sizeof(save_name),"%s/frontier-c.txt",argv[1]);
 char a[132],b[132];snprintf(a,sizeof(a),"RelayQA\n%048d\n",1);snprintf(b,sizeof(b),"LocalQA\n%048d\n",2);
 char relay[2080],local[2080];snprintf(relay,sizeof(relay),"%s.online",save_name);snprintf(local,sizeof(local),"%s.direct",save_name);
 assert(vf_profile_write(relay,a,strlen(a))&&vf_profile_write(local,b,strlen(b)));
 load_profile();assert(!strcmp(profile_name,"RelayQA")&&strlen(profile_token)==48&&profile_token[47]=='1');
#ifndef __ANDROID__
 assert(strlen(direct_token)==48&&direct_token[47]=='2'&&strcmp(profile_token,direct_token));
 menu_click(240,300);assert(zone==2&&!join_direct);menu_click(600,420);assert(join_direct&&editing_name);
 menu_click(600,420);assert(!join_direct&&!join_fresh);
#else
 assert(!join_direct&&!direct_token[0]);
#endif
 assert(!vf_profile_write(relay,"not a profile",13));
 SDL_Quit();puts("Separate direct and relay profiles, desktop local mode selector, invalid profile write rejected.");
}
