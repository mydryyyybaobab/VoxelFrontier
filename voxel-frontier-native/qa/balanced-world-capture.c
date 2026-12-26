/* Actual Native renderer, controlled elevated QA camera; no terrain edits. */
#define main vf_capture_app
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
static void capture(const char *dir,const char *label,int x,int z){state=p;state.x=x+.5;state.y=55.5;state.z=z+.5;state.eye=1.62;state.actor_count=0;state.time=150;state.weather=VF_CLEAR;
 user_settings[NS_LOW]=0;user_settings[NS_RANGE]=5;user_settings[NS_RES]=125;user_settings[NS_GRAPHICS]=2;view_half=tanf(101.f*.00872664625997f);zone=1;loaded=0;refill();world(0,-1.55f);
 SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(frame,SW,SH,32,SW*4,SDL_PIXELFORMAT_ARGB8888);assert(s);char path[2048];assert(snprintf(path,sizeof path,"%s/%s.bmp",dir,label)>0);assert(SDL_SaveBMP(s,path)==0);SDL_FreeSurface(s);
}
int main(int argc,char **argv){assert(argc==3&&SDL_Init(SDL_INIT_VIDEO)==0);char path[2048],msg[VF_TEXT];
 for(int balanced=0;balanced<2;balanced++){
  assert((balanced?vf_create_world(argv[1],6042,path,sizeof path,msg):vf_create_classic_world(argv[1],6042,path,sizeof path,msg)));
  assert(parity_world.villages.gen==(balanced?15:14));capture(argv[2],balanced?"balance-origin":"classic-origin",0,0);Place site=nearest_site(0,0,GEOVILLAGE);assert(site.valid);
  printf("%s closest village X %d Z %d, biome %d\n",balanced?"balance":"classic",site.x,site.z,site.biome);capture(argv[2],balanced?"balance-village":"classic-village",site.x,site.z);assert(vf_close(msg));
 }
 render_workers_shutdown();SDL_Quit();return 0;
}
