#include "net.h"
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int wait_ready(char *msg){
 for(int i=0;i<640;i++){int r=vn_ready(msg);if(r)return r;SDL_Delay(25);}
 return 0;
}
static void probe(const char *endpoint,int phase){
 char m[VF_TEXT]={0};
 assert(vn_check_relay(endpoint,m)&&wait_ready(m)==2);
 assert(vn_relay_phase()==phase);vn_stop();
}
int main(int argc,char **argv){
 assert(argc==3);assert(SDL_Init(SDL_INIT_TIMER)==0);
 const char *origin=argv[1],*code=argv[2];char m[VF_TEXT]={0},a[49],b[49],cmd[12],norm[41];
 assert(vn_invite_code(" https://voxel-frontier-relay.onrender.com/#coop=abCD-efgh-1234-5678-9jkm-npqr\n",norm));
 assert(!strcmp(norm,"ABCDEFGH123456789JKMNPQR"));
 assert(!vn_invite_code("ABCDEFGHIJKLMNOPQRSTUVWX",norm));
 assert(!vn_invite_code("ABCDEFGH123456789JKMNPQRSTUVWXYZA",norm));
 assert(!vn_invite_code("https://voxel-frontier-relay.onrender.com.evil/#coop=abcd1234567890",norm));
 assert(!vn_invite_code("http://voxel-frontier-relay.onrender.com/#coop=abcd1234567890",norm));
 assert(!vn_invite_code("https://voxel-frontier-relay.onrender.com/#coop=abcd1234567890&extra=1",norm));
 assert(!vn_invite_code("https://name@voxel-frontier-relay.onrender.com/#coop=abcd1234567890",norm));
 assert(!vn_check_relay("http://127.0.0.2:18080",m));
 assert(!vn_check_relay("http://127.0.0.1:65536",m));
 assert(!vn_check_relay("http://127.0.0.1:8080/#else",m));
 probe(origin,VN_RELAY_ELECTING);
 puts("waiting-ok");fflush(stdout);assert(fgets(cmd,sizeof(cmd),stdin));
 probe(origin,VN_RELAY_ONLINE);
 assert(vn_start_named("ABCDEFGHIJKL12345678",origin,"NativeTest",NULL,m)&&wait_ready(m)==-1);
 vn_stop();
 assert(vn_start_named(code,origin,"NativeTest",NULL,m)&&wait_ready(m)==1&&vn_profile(a));
 vn_stop();
 puts("connected-ok");fflush(stdout);assert(fgets(cmd,sizeof(cmd),stdin));
 probe(origin,VN_RELAY_OFFLINE);
 puts("offline-ok");fflush(stdout);assert(fgets(cmd,sizeof(cmd),stdin));
 probe(origin,VN_RELAY_ONLINE);
 char missing[49];memset(missing,'0',48);missing[48]=0;
 assert(vn_start_named(code,origin,"MissingTest",missing,m)&&wait_ready(m)==-1&&!vn_profile(b));
 vn_stop();
 assert(vn_start_named(code,origin,"NativeTest",a,m)&&wait_ready(m)==1&&vn_profile(b));
 assert(!strcmp(a,b));vn_stop();SDL_Quit();
 puts("same-profile-ok");
}
