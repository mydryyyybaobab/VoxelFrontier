#include "../net.c"
#include "../combat-native.inc"
#include <assert.h>
static void snapshot(int hit,int strike){
 char data[2048];
 snprintf(data,sizeof(data),"{\"biome\":\"depths\",\"time\":44,\"rev\":1,\"self\":{\"pos\":{\"x\":4120,\"y\":30,\"z\":0},\"hp\":18,\"food\":20,\"hitSeq\":%d,\"hitDamage\":2,\"strikeSeq\":%d,\"strikeDamage\":6,\"critical\":true},\"mobs\":[{\"id\":\"archer\",\"kind\":\"bone_archer\",\"pos\":{\"x\":4124,\"y\":30,\"z\":0},\"attackCue\":\"arrow\",\"attackTarget\":{\"x\":4120,\"y\":31.2,\"z\":0}}],\"projectiles\":[{\"kind\":\"ember\",\"pos\":{\"x\":4122,\"y\":31,\"z\":0},\"yaw\":1,\"pitch\":0.2}]}",hit,strike);
 Tok tok[512];Reader r={data,tok,0,0};assert(value(&r,0)==0);parse_snapshot(&r,SDL_GetTicks64());
}
int main(void){
 assert(SDL_Init(SDL_INIT_TIMER)==0);lock=SDL_CreateMutex();assert(lock);
 VFCombatFeedback f={0};snapshot(4,11);vf_combat_feed(&f,&view,1);
 assert(!f.hit_until&&!f.strike_until&&view.actor_count==2&&view.actors[0].cue==VF_CUE_ARROW&&view.actors[0].has_target);
 assert(fabs(view.actors[0].target_y-31.2)<1e-5&&fabs(view.actors[1].pitch-.2)<1e-5);
 snapshot(5,12);vf_combat_feed(&f,&view,2);
 assert(f.hit_until==2+.65&&f.strike_until==2+.65&&f.hit_damage==2&&f.strike_damage==6&&f.critical);
 snapshot(4,11);vf_combat_feed(&f,&view,2.2);snapshot(5,12);vf_combat_feed(&f,&view,2.3);
 assert(f.hit_until==2+.65&&f.strike_until==2+.65);
 SDL_DestroyMutex(lock);SDL_Quit();puts("Combat wire: decoded Go-like cue/target and sequences; stale/repeated snapshots don't replay.");
}
