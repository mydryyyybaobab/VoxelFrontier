#define main vf_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
static uint32_t expected_frame[SW*SH];static float expected_depth[SW*SH];
static void save_image(const char *path){
 SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(frame,SW,SH,32,SW*4,SDL_PIXELFORMAT_ARGB8888);
 assert(s&&SDL_SaveBMP(s,path)==0);SDL_FreeSurface(s);
}
static void original_cache(void){
 uint8_t expected[SPAN*SPAN]={0};int n=0,from=(DIAM/2-active_chunk_radius)*16,to=(DIAM/2+active_chunk_radius+1)*16;
 for(int z=from;z<to;z++)for(int x=from;x<to;x++)for(int h=0;h<64;h++){
  int bl=map[offset(x,h,z)];if(bl&&bl!=16&&!(bl>=38&&bl<=44)&&bl!=45&&bl!=55&&!(bl>=30&&bl<=37))expected[z*SPAN+x]=(uint8_t)h;
  if((bl==45||bl==55)&&n<160){assert(lamps[n].x==x+minx&&lamps[n].y==h&&lamps[n].z==z+minz&&lamps[n].b==bl);n++;}
 }
 assert(n==lamp_count&&!memcmp(expected,upper,sizeof(expected)));
}
static int cmpd(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static double median(const VFRenderJob *job,int parallel){
 double t[9];for(int i=0;i<9;i++){uint64_t begin=SDL_GetPerformanceCounter();if(parallel)render_parallel(job);else render_rows(job,0,job->sh);t[i]=1000.*(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency();}
 qsort(t,9,sizeof(double),cmpd);return t[4];
}
static void parity(const VFRenderJob *job,int quality){
 view_quality=quality;render_rows(job,0,job->sh);memcpy(expected_frame,frame,sizeof(frame));memcpy(expected_depth,depth,sizeof(depth));
 render_parallel(job);assert(!memcmp(expected_frame,frame,sizeof(frame))&&!memcmp(expected_depth,depth,sizeof(depth)));
 double serial=median(job,0),parallel=median(job,1);
 printf("quality %d: serial %.3f ms, parallel %.3f ms, exact %d pixels/depth (%d workers)\n",quality,serial,parallel,SW*SH,render_workers_count);
}
int main(int argc,char **argv){
 assert(argc==6);char msg[VF_TEXT],fresh[2048];assert(vf_create_world(argv[1],184763,fresh,sizeof fresh,msg)&&world_gen==2);assert(SDL_Init(SDL_INIT_VIDEO)==0);
 Place town=nearest_site(0,0,GEOVILLAGE);assert(town.valid);p.x=town.x+.5;p.z=town.z+9.5;p.y=town.y+1.01;p.time=92;resident_modern_sync();zone=1;vf_state(&state);state.weather=VF_CLEAR;state.actor_count=0;refill();original_cache();
 vf_sky_init();float yaw=2.95f,pitch=-.03f,sy=sinf(yaw),cy=cosf(yaw),sp=sinf(pitch),cp=cosf(pitch);V o={state.x,state.y+state.eye,state.z},f={sy*cp,sp,cy*cp},r={cy,0,-sy},u={-sy*sp,cp,-cy*sp};
 view_far=56;view_sample_pixel=view_half/SH;browser_projection(r,u,f);browser_lights(o,r,"");scene_update(1.0);
 VFRenderJob job={o,f,r,u,vf_sky_prepare(state.time,state.weather,state.dimension,state.biome),0,1,SW,SH,0,NULL};
 for(int q=0;q<4;q++)parity(&job,q);
 assert(render_workers_count>0);view_quality=2;render_parallel(&job);save_image(argv[2]);
 view_quality=3;render_parallel(&job);cinema_bloom();save_image(argv[3]);assert(memcmp(expected_frame,frame,sizeof(frame))!=0);
 for(int i=0;i<SW*SH;i++)assert((frame[i]>>24)==255);
 int out[NS_COUNT];assert(settings_parse("VFSET1 75 10 3 0 3 0 125 55 0 0 0 1\n",out)&&out[NS_GRAPHICS]==3);assert(!settings_parse("VFSET1 75 10 3 0 4 0 125 55 0 0 0 1\n",out));
 /* An isolated render-only water/shore fixture, never written to the world. */
 memset(map,0,sizeof(map));memset(upper,0,sizeof(upper));minx=minz=-80;active_chunk_radius=3;lamp_count=0;scene_reset();
 for(int z=-40;z<40;z++)for(int x=-40;x<40;x++){
  int inside=x>=-5&&x<=7&&z>=-1&&z<18;
  map[offset(x-minx,12,z-minz)]=inside?6:1;
  upper[(z-minz)*SPAN+x-minx]=12;
  if(inside)map[offset(x-minx,13,z-minz)]=16;
  else map[offset(x-minx,13,z-minz)]=1,upper[(z-minz)*SPAN+x-minx]=13;
 }
 for(int z=2;z<10;z++)for(int y=14;y<18;y++){map[offset(-6-minx,y,z-minz)]=y%2?7:3;upper[(z-minz)*SPAN-6-minx]=(uint8_t)y;}
 state.time=65;state.weather=VF_CLEAR;state.dimension=0;state.biome=2;
 yaw=.23f;pitch=-.13f;sy=sinf(yaw);cy=cosf(yaw);sp=sinf(pitch);cp=cosf(pitch);
 o=(V){-.5f,15.7f,-5.f};f=(V){sy*cp,sp,cy*cp};r=(V){cy,0,-sy};u=(V){-sy*sp,cp,-cy*sp};
 browser_projection(r,u,f);browser_lights(o,r,"");job=(VFRenderJob){o,f,r,u,vf_sky_prepare(state.time,state.weather,state.dimension,state.biome),0,1,SW,SH,0,NULL};
 view_quality=2;render_parallel(&job);save_image(argv[4]);memcpy(expected_frame,frame,sizeof(frame));
 view_quality=3;render_parallel(&job);cinema_bloom();save_image(argv[5]);
 int changed=0;for(int i=0;i<SW*SH;i++)changed+=frame[i]!=expected_frame[i];assert(changed>1000);printf("Water fixture: %d changed pixels in Ultra\n",changed);
 /* Reduced resolution uses a separate bounded scratch buffer; compare every
    sample for both default and forced single-thread fallback. */
 job.sw=SW*3/4;job.sh=SH*3/4;job.scratch=1;size_t bytes=(size_t)job.sw*job.sh*sizeof(RenderScratch);
 RenderScratch *serial=malloc(bytes),*parallel=malloc(bytes);assert(serial&&parallel);
 job.sample=serial;view_sample_pixel=view_half/job.sh;browser_projection(r,u,f);browser_lights(o,r,"");render_rows(&job,0,job.sh);
 job.sample=parallel;render_parallel(&job);assert(!memcmp(serial,parallel,bytes));
 memset(parallel,0,bytes);render_thread_override=1;render_parallel(&job);assert(!memcmp(serial,parallel,bytes));render_thread_override=0;
 free(serial);free(parallel);printf("Reduced scale: %d exact samples; forced single-thread fallback equal\n",job.sw*job.sh);
 render_workers_shutdown();SDL_Quit();assert(vf_close(msg));puts("Native cinema: stable original cache, exact serial/parallel pixels and depth, safe quality setting, screenshot capture passed.");return 0;
}
