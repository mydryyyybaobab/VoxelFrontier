#define main vf_scene_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],42,msg));zone=1;
 assert(SDL_Init(SDL_INIT_TIMER)==0);
 for(int x=-3;x<=4;x++)for(int z=-2;z<=7;z++){
  assert(put(x,44,z,STONE));for(int y=45;y<=52;y++)assert(put(x,y,z,AIR));
 }
 p.x=p.z=.5;p.y=45.01;p.eye=1.62;p.time=420;
 assert(put(0,45,2,CHEST));assert(put(2,45,2,KILN));
 int kiln=ensure_container(2,45,2,KILN);assert(kiln>=0);containers[kiln].fuel=5;
 vf_state(&state);assert(state.heat_count==1&&state.open_chest_count==0);refill();
 scene_reset();scene_update(1);Hit closed,open;
 int cloud_found=0;
 for(int x=-2;x<=2&&!cloud_found;x++)for(int z=-2;z<=2&&!cloud_found;z++){
  uint32_t h=((uint32_t)(x+91)*374761393u)^((uint32_t)(z+37)*668265263u);if(h%5==0)continue;
  V eye={x*32.f+h%13+2,45,z*32.f+((h>>5)%15)+2};float t;uint32_t color;
  assert(scene_cloud_ray(eye,(V){0,1,0},0,100,&t,&color)&&t>10&&t<20);
  assert(!scene_cloud_ray(eye,(V){0,-1,0},0,100,&t,&color));
  cloud_found=1;
 }
 assert(cloud_found);
 assert(scene_chest_ray((V){.5f,2,.5f},(V){0,-1,0},0,45,2,31,0,0,3,&closed));
 last.yaw=0;last.pitch=-.38f;assert(vf_action(VA_USE,NULL,0,0,msg)&&p.station==VS_CHEST);
 vf_state(&state);assert(state.open_chest_count==1);
 scene_update(1.1);scene_update(1.2);scene_update(1.3);
 float angle=scene_chest_angle(0,45,2);assert(angle>1);
 /* The raised lid moves above the original block while the body is still solid. */
 assert(scene_chest_ray((V){.5f,2,.8f},(V){0,-1,0},0,45,2,31,1,0,3,&open));
 assert(open.t<closed.t);
 browser_projection((V){1,0,0},(V){0,1,0},(V){0,0,1});
 browser_lights((V){.5f,46.6f,.5f},(V){1,0,0},"");
 int heat=0;for(int i=0;i<view_light_count;i++)if(view_lights[i].radius==6&&view_lights[i].p.x==2.5f)heat=1;assert(heat);
 containers[kiln].fuel=0;vf_state(&state);browser_lights((V){.5f,46.6f,.5f},(V){1,0,0},"");
 for(int i=0;i<view_light_count;i++)assert(view_lights[i].radius!=6);
 assert(vf_action(VA_CLOSE,NULL,0,0,msg));vf_state(&state);
 for(int i=1;i<=10;i++)scene_update(1.3+i*.1);
 assert(scene_chest_angle(0,45,2)<.002f);
 assert(put(1,48,3,5));assert(put(1,48,3,AIR));vf_state(&state);assert(state.scene_event_count==1);scene_update(2.4);assert(scene_leaf_count==1);scene_update(2.5);assert(scene_leaf_count==1);
 refill();scene_draw_leaves((V){.5f,46.6f,.5f},(V){0,0,1},(V){1,0,0},(V){0,1,0},240,5.1);assert(scene_leaf_count==0);
 assert(vf_close(msg)&&vf_open_existing(argv[1],msg));vf_state(&state);assert(state.scene_event_count==0&&state.open_chest_count==0);
 assert(vf_close(msg));SDL_Quit();
 puts("Scene props: real chest opens/decays, raised lid ray, burning kiln light and extinction, one leaf event/expiry, no replay on reload.");
}
