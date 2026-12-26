#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define main vf_visual_bench_unused_app
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
#ifndef _WIN32
#include <sys/resource.h>
#endif
static int cmp(const void *a,const void *b){double p=*(const double*)a,q=*(const double*)b;return(p>q)-(p<q);}
static void bench(const char *scene,float yaw,float pitch){
 uint64_t freq=SDL_GetPerformanceFrequency();
 double ms[31];uint32_t checksum=2166136261u;
 vf_state(&state);state.weather=VF_CLEAR;state.actor_count=0;refill();
 for(int i=0;i<7;i++)world(yaw,pitch);
 for(int i=0;i<31;i++){
  uint64_t t=SDL_GetPerformanceCounter();
  world(yaw+.002f*(float)(i%11-5),pitch);
  ms[i]=1000.*(SDL_GetPerformanceCounter()-t)/freq;
  for(int j=0;j<SW*SH;j+=13){checksum^=frame[j];checksum*=16777619u;}
 }
 qsort(ms,31,sizeof(*ms),cmp);printf("%s median %.3f ms p90 %.3f ms image-check %08x\n",scene,ms[15],ms[27],checksum);
}
int main(int argc,char **argv){
 assert(argc==2);char msg[VF_TEXT];
 assert(SDL_Init(SDL_INIT_TIMER)==0&&vf_open_parity_seed(argv[1],184763,msg));
 zone=1;p.time=150;bench("acacia",.65f,-.12f);
 Place s=nearest_site(0,0,GEOVILLAGE);assert(s.valid);
 p.x=s.x+.5;p.y=s.y+2.01;p.z=s.z+8.5;p.time=191;bench("village",2.94f,-.08f);
 assert(put(0,34,0,3));
 for(int z=0;z<10;z++)for(int x=0;x<7;x++){
  assert(put(x,34,z,3)&&put(x,38,z,3));
  for(int y=35;y<38;y++)assert(put(x,y,z,x==0||x==6||z==0||z==9?3:0));
 }
 assert(put(2,35,4,55)&&put(5,35,6,45));
 p.x=3.5;p.y=35.01;p.z=2.5;p.time=150;bench("lantern-cave",.1f,-.05f);
 assert(vf_close(msg));
#ifndef _WIN32
 struct rusage usage;if(getrusage(RUSAGE_SELF,&usage)==0)printf("maxRSS %ld KiB (Linux)\n",usage.ru_maxrss);
#endif
 SDL_Quit();
 return 0;
}
