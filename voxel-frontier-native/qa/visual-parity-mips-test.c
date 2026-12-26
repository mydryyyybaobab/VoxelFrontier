#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define main vf_ignore_for_mip_test
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(void){
 browser_projection((V){1,0,0},(V){0,1,0},(V){0,0,1});
 view_mips_init();
 uint32_t a=atlas_sample(20,.135f,.367f,0),b=atlas_sample(20,.135f,.367f,1);
 uint32_t q=atlas_sample(20,.135f,.367f,.5f);
 assert(a==vf_tiles32[20*1024+11*32+4]);
 assert(b==vf_tiles16[20*256+5*16+2]);
 for(unsigned s=0;s<32;s+=8)assert((q>>s&255)==((a>>s&255)+(b>>s&255)+1)/2);
 assert(atlas_sample(20,-3.865f,4.367f,.5f)==q);
 assert(atlas_sample(20,0,.1,5)==atlas_sample(20,.9,.9,5));
 VFTextureDerivatives v=view_derivatives((V){0,0,1},(Hit){20,1,0,0,0,2});
 float footprint=20*view_half/SH;
 assert(fabsf(v.dx.x-footprint)<1e-7f&&fabsf(v.dy.y-footprint)<1e-7f);
 float lod=view_lod(v,0,1,1,1);
 assert(fabsf(lod-log2f(footprint*32))<1e-6f);
 V cam={-9.5f,25.6f,-11.5f};
 assert(browser_chunk_visible(cam,8,42)&&!browser_chunk_visible(cam,8,-45)&&!browser_chunk_visible(cam,0,95));
 minx=-64;minz=-64;view_cull_frame(cam);
 for(int z=minz;z<minz+SPAN;z++)for(int x=minx;x<minx+SPAN;x++)
  assert(browser_chunk_visible(cam,x,z)==view_cull_chunk(cam,(int)floorf(x/16.f)*16,(int)floorf(z/16.f)*16));
 puts("Desktop sampler passes fractional/terminal mip, wrapping, derivative and chunk-cull checks.");
 return 0;
}
