#include "net.c"
#include <assert.h>
#define P "{\"x\":4111.5,\"y\":30,\"z\":0}"
#define A(name) "{\"kind\":\"" name "\",\"pos\":" P "}"
int main(void){
 static Tok tokens[4096];
 const char *payload="{\"self\":{\"pos\":" P ",\"hp\":20,\"target\":{\"kind\":\"mob\",\"name\":\"bone_archer\",\"hp\":14}},"
 "\"players\":[{\"pos\":" P "}],"
 "\"mobs\":[" A("ember_sentry") "," A("bone_archer") "," A("basalt_knight") "," A("kiln_warden") "," A("zombie") "],"
 "\"projectiles\":[" A("ember") "," A("arrow") "," A("unknown") "],"
 "\"villagers\":[" A("villager") "],\"drops\":[{\"pos\":" P "}],"
 "\"weather\":\"rain\",\"biome\":\"depths\",\"rev\":1}";
 Reader r={payload,tokens,0,0};
 assert(SDL_Init(SDL_INIT_TIMER)==0);
 lock=SDL_CreateMutex();assert(lock);
 assert(value(&r,0)==0);parse_snapshot(&r,0);
 assert(view.dimension&&view.weather==VF_CLEAR);
 assert(view.actor_target==16&&view.actor_hp==14);
 const int expected[]={6,13,16,14,15,1,17,18,19,5};
 assert(view.actor_count==(int)(sizeof expected/sizeof *expected));
 for(int i=0;i<view.actor_count;i++){
  assert(view.actors[i].type==expected[i]);
  assert(view.actors[i].x==4111.5f);
 }
 SDL_DestroyMutex(lock);SDL_Quit();puts("co-op actor wire snapshot fixture: OK");
}
