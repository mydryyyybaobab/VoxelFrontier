#define main vf_app_main
#include "client.c"
#undef main
#include "solo.c"
#include <assert.h>
static void near(double a,double b,double eps){assert(fabs(a-b)<eps);}
static V pick(float x,float y,float z) {
 V out;VFISOPoint point=iso_project(&iso_camera,(V){x,y,z});
 assert(iso_pick_point(point.x,point.y,&out));return out;
}
static void screenshot(const char *path){
 if(!path||!*path)return;
 SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormatFrom(frame,SW,SH,32,SW*4,SDL_PIXELFORMAT_ARGB8888);
 assert(surface&&SDL_SaveBMP(surface,path)==0);SDL_FreeSurface(surface);
}
int main(int argc,char **argv){
 assert(argc==2);char err[VF_TEXT];assert(vf_open_seed(argv[1],184763u,err));
 SDL_Init(SDL_INIT_TIMER);
 assert(iso_layer(14,1)==14&&iso_layer(14,2)==14&&iso_layer(14,0)==8);
 assert(iso_layer(68,1)==59&&iso_layer(109,1)==61&&iso_layer(45,2)==7);
 zone=1;
 Place town=nearest_site(0,0,GEOVILLAGE);assert(town.valid);
 p.x=town.x+.5;p.z=town.z+9.5;p.y=town.y+1.01;p.time=139;
 vf_state(&state);refill();
 iso_world(0);assert(iso_ready&&iso_count>600);
 unsigned pixels=0;
 for(int i=0;i<SW*SH;i++) pixels+=!!iso_pixel[i];
 assert(pixels>SW*SH/2);
 screenshot(getenv("VF_ISO_CAPTURE"));
 uint64_t t0=SDL_GetPerformanceCounter();
 for(int j=0;j<12;j++)iso_world(j*.02f);
 const double ms=(SDL_GetPerformanceCounter()-t0)*1000./SDL_GetPerformanceFrequency()/12;
 p.x=.5;p.y=55.001;p.z=.5;p.eye=1.62;
 for(int x=-8;x<=8;x++)for(int z=-8;z<=8;z++){
  assert(put(x,54,z,1));
  for(int y=55;y<=63;y++)assert(put(x,y,z,0));
 }
 assert(put(1,55,2,80));
 assert(put(-2,55,2,84));
 vf_state(&state);refill();iso_world(0);
 assert(!iso_camera.under&&iso_camera.layer==55);
 V expected={.35f,54.78f,.83f};
 VFISOPoint screen=iso_project(&iso_camera,expected);
 V unproject=iso_unproject(&iso_camera,screen.x,screen.y,expected.y);
 near(unproject.x,expected.x,1e-5);near(unproject.z,expected.z,1e-5);
 V slab=pick(1.5f,55.5f,2.5f);
 assert(slab.x>1&&slab.x<2&&slab.z>2&&slab.z<3);near(slab.y,55.496f,1e-5);
 V lo=pick(-1.29f,55.5f,2.43f);
 V hi=pick(-1.74f,56,2.45f);
 assert(lo.x> -1.5&&lo.x< -1&&hi.x> -2&&hi.x< -1.5);
 near(lo.y,55.496f,1e-5);near(hi.y,55.996f,1e-5);
 VFISOPoint slab_screen=iso_project(&iso_camera,(V){1.5f,55.5f,2.5f});
 VFInput input={.attack=1};
 assert(iso_aim(slab_screen.x,slab_screen.y,1.62f,&input.yaw,&input.pitch));
 vf_tick(&input,1);
 assert(p.target&&p.tx==1&&p.ty==55&&p.tz==2);
 assert(block(1,55,2)==80&&loot_item("stone_pick",1));
 for(int n=0;n<9;n++)if(!strcmp(p.bag[n].id,"stone_pick"))input.slot=n;
 for(int n=0;n<90&&block(1,55,2)!=0;n++)vf_tick(&input,5);
 assert(block(1,55,2)==0);
 assert(put(0,57,0,3));vf_state(&state);refill();iso_world(0);assert(iso_camera.under&&iso_camera.cap==56);
 for(int j=-10;j<=10;j++){
  VFInput f={.forward=1,.yaw=j*.3f},r={.strafe=1,.yaw=f.yaw};iso_move(&f);iso_move(&r);
  double s=sin(f.yaw),c=cos(f.yaw),q=.70710678;
  near(s*f.forward+c*f.strafe,-q,1e-6);near(c*f.forward-s*f.strafe,q,1e-6);
  near(s*r.forward+c*r.strafe,q,1e-6);near(c*r.forward-s*r.strafe,q,1e-6);
 }
 float yaw=1.2f,pitch=.22f;
 iso_switch(&yaw,&pitch);assert(iso_enabled&&!iso_ready);near(pitch,-.42f,1e-6);
 iso_cursor(WW/2,WH/2);assert(iso_pointer&&iso_pointer_x==SW/2&&iso_pointer_y==SH/2);
 iso_switch(&yaw,&pitch);assert(!iso_enabled&&!iso_pointer);near(yaw,1.2f,1e-6);near(pitch,.22f,1e-6);
 assert(vf_close(err));SDL_Quit();
 printf("Native isometric full painter/cutaway, exact slab + two stair faces, actual slab mining, screen-relative motion, angle restoration. %u painted pixels; %.2f ms/frame.\n",pixels,ms);
 return 0;
}
