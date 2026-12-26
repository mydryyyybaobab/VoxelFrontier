#include "../net.c"
#include <assert.h>
int main(void){
 const char *json="{\"heatSources\":[{\"x\":1,\"y\":50,\"z\":2},{\"x\":1,\"y\":50,\"z\":2},{\"x\":1.25,\"y\":50,\"z\":2},{\"x\":0,\"y\":64,\"z\":0},{\"x\":999999,\"y\":50,\"z\":2},{\"y\":42,\"z\":1}]}";
 static Tok tokens[16000];Reader r={json,tokens,0,0};assert(root_json(&r));
 VFScenePos out[VF_SCENE_PROPS];int n=net_scene_points(&r,field(&r,0,"heatSources"),out);assert(n==1&&out[0].x==1&&out[0].y==50&&out[0].z==2);
 VFState s={0};for(int i=0;i<80;i++)vf_scene_leaf_removed(&s,i,4,2,5);
 assert(s.scene_event_count==VF_SCENE_EVENTS&&s.scene_seq==80&&s.scene_events[0].seq==17);
 vf_scene_leaf_removed(&s,0,0,0,3);assert(s.scene_seq==80);
 puts("Scene wire: bounded exact integer coordinates, malformed and duplicate rejected; leaf queue bounded.");
}
