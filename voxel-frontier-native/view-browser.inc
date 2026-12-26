/* Native sampler and lighting for the original Field Press style. The
 * original GLSL uses world-space UVs, nearest tiles plus mip filtering,
 * transparent glass/water, and four warm lights. No GL context is required. */
#include "browser-tiles.h"
#include "sky-browser.inc"
typedef struct { V p; float radius; } VFWorldLight;
static VFWorldLight view_lights[4];
static int view_light_count;
static float fracf(float x){return x-floorf(x);}
static float view_half=0.76732698798f; /* tan(75°/2), as in render.js */
/* Match the desktop web default (3 chunks streamed, farDist=56).
   Native renders to half-resolution before presentation, but chooses mip
   levels from the 1× pixel footprint of the original logical viewport. */
static float view_far=56.f;
static V view_du,view_dv,view_forward;
static int view_quality=2;
static float view_sample_pixel=0;
static unsigned char view_cull[DIAM*DIAM];
static int view_cull_valid;
static int view_cull_x,view_cull_z;
static void browser_projection(V r,V u,V f){
 const float pixel=view_sample_pixel>0?view_sample_pixel:view_half/SH;
 view_du=(V){r.x*pixel,r.y*pixel,r.z*pixel};
 view_dv=(V){u.x*pixel,u.y*pixel,u.z*pixel};
 view_forward=f;
 view_cull_valid=0;
}
static int view_cull_chunk(V o,int cx,int cz){
 const float dx=cx+8-o.x,dz=cz+8-o.z;
 const float cull=view_far+12.f;
 return dx*dx+dz*dz<=cull*cull&&dx*view_forward.x+dz*view_forward.z>=-22.f;
}
static int browser_chunk_visible(V o,int x,int z){
 unsigned bx=(unsigned)(x-minx),bz=(unsigned)(z-minz);
 if(view_cull_valid&&view_cull_x==minx&&view_cull_z==minz&&bx<SPAN&&bz<SPAN)
  return view_cull[(bz>>4)*DIAM+(bx>>4)];
 return view_cull_chunk(o,(int)floorf(x/16.f)*16,(int)floorf(z/16.f)*16);
}
static void view_cull_frame(V o){
 for(int j=0;j<DIAM;j++)for(int i=0;i<DIAM;i++)view_cull[j*DIAM+i]=(unsigned char)view_cull_chunk(o,minx+i*16,minz+j*16);
 view_cull_x=minx;view_cull_z=minz;view_cull_valid=1;
}
static uint32_t view_tiny2[64*4],view_tiny1[64];
static int view_tiny_ready;
static uint32_t view_average(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
 uint32_t r=0;
 for(unsigned s=0;s<32;s+=8){
  unsigned v=(a>>s&255)+(b>>s&255)+(c>>s&255)+(d>>s&255);
  r|=((v+2)/4)<<s;
 }
 return r;
}
static void view_mips_init(void){
 if(view_tiny_ready)return;
 for(int l=0;l<64;l++){
  for(int y=0;y<2;y++)for(int x=0;x<2;x++){
   const uint32_t *a=vf_tiles4+l*16+y*8+x*2;
   view_tiny2[l*4+y*2+x]=view_average(a[0],a[1],a[4],a[5]);
  }
  const uint32_t *a=view_tiny2+l*4;
  view_tiny1[l]=view_average(a[0],a[1],a[2],a[3]);
 }
 view_tiny_ready=1;
}
static uint32_t view_fetch(int l,float u,float v,unsigned level){
 const uint32_t *maps[]={vf_tiles32,vf_tiles16,vf_tiles8,vf_tiles4,view_tiny2,view_tiny1};
 unsigned shift=5-level,n=1u<<shift;
 unsigned x=(unsigned)(u*n)&(n-1),y=(unsigned)(v*n)&(n-1);
 return maps[level][((unsigned)l<<(2*shift))+(y<<shift)+x];
}
static uint32_t atlas_sample(int l,float u,float v,float lod){
 u=fracf(u);v=fracf(v);
 unsigned level=(unsigned)lod;
 uint32_t a=view_fetch(l,u,v,level);
 if(level>=5||lod==level)return a;
 uint32_t b=view_fetch(l,u,v,level+1),c=0;
 float w=lod-level;
 for(unsigned s=0;s<32;s+=8){unsigned av=a>>s&255,bv=b>>s&255;c|=(unsigned)(av+(bv-(float)av)*w+.5f)<<s;}
 return c;
}
typedef struct {V dx,dy;} VFTextureDerivatives;
static VFTextureDerivatives view_derivatives(V d,Hit h){
 float v=h.axis==0?d.x:h.axis==1?d.y:d.z;
 if(fabsf(v)<1e-6f)return (VFTextureDerivatives){0};
 V r=view_du,u=view_dv;
 float a=(h.axis==0?r.x:h.axis==1?r.y:r.z)/v,b=(h.axis==0?u.x:h.axis==1?u.y:u.z)/v;
 /* Derivatives of a pinhole ray intersection with the shading plane. */
 return (VFTextureDerivatives){{(r.x-d.x*a)*h.t,(r.y-d.y*a)*h.t,(r.z-d.z*a)*h.t},
                                {(u.x-d.x*b)*h.t,(u.y-d.y*b)*h.t,(u.z-d.z*b)*h.t}};
}
static float view_lod(VFTextureDerivatives p,int u,int v,float su,float sv){
 V a=p.dx,b=p.dy;
 float x=(u==0?a.x:u==1?a.y:a.z)*su,y=(v==0?a.x:v==1?a.y:a.z)*sv;
 float z=(u==0?b.x:u==1?b.y:b.z)*su,w=(v==0?b.x:v==1?b.y:b.z)*sv;
 float footprint=fmaxf(x*x+y*y,z*z+w*w)*1024.f;
 return footprint>1?fminf(5,.5f*log2f(footprint)):0;
}
static float view_brightness(uint32_t c){return .333f/255.f*((c>>16&255)+(c>>8&255)+(c&255));}
static int atlas_layer(int b,int axis,int sign){
 if(b>=80&&b<128)b=(b-80)/8==0?3:(b-80)/8==1?7:67+(b-80)/8;
 if(water(b))return 16;
 if(b==1)return axis==1?(sign>0?1:2):20;
 if(axis==1&&(b==4||b==20||b==22||b==24))return 21;
 if(b==68)return axis==1?59:58;
 if(b>=69&&b<=72)return b-9;
 if(b==14)return axis==2&&sign>0?14:8;
 if(b==15)return axis==1?(sign>0?40:15):axis==2&&sign>0?42:41;
 if(b>=46&&b<=53)return b>=50?44:43;
 if(b==54)return 45;
 if(b>=56&&b<=67)return b-10;
 if(b==129||b==130)return 3; /* decorative brass render material */
 if(b>=20&&b<=37)return b+2;
 return b>0&&b<20?b:3;
}
static int height_at(float x,float z){
 int i=(int)floorf(x)-minx,j=(int)floorf(z)-minz;
 return (unsigned)i<SPAN&&(unsigned)j<SPAN?upper[j*SPAN+i]:-128;
}
static void browser_lights(V eye,V right,const char *held){
 float dist[4]={0};
 view_mips_init();
 view_cull_frame(eye);
 view_light_count=0;
 for(int i=-1;i<lamp_count+(state.heat_count<VF_SCENE_PROPS?state.heat_count:VF_SCENE_PROPS);i++){
  VFWorldLight l;
  if(i<0){
   int lantern=!strcmp(held,"expedition_lantern");
   if(!lantern&&strcmp(held,"torch"))continue;
   l=(VFWorldLight){{eye.x+right.x*.37f,eye.y-.34f,eye.z+right.z*.37f},lantern?10.f:7.f};
  }else if(i>=lamp_count){
   VFScenePos p=state.heat_sources[i-lamp_count];l=(VFWorldLight){{p.x+.5f,p.y+.5f,p.z+.5f},6.f};
  }else{
   int a=lamps[i].b==55;
   l=(VFWorldLight){{lamps[i].x+.5f,lamps[i].y+(a?.40f:.68f),lamps[i].z+.5f},a?14.f:9.f};
  }
  V delta={l.p.x-eye.x,l.p.y-eye.y,l.p.z-eye.z};float d=dot(delta,delta);
  if(d>=400)continue;
  int j=view_light_count;while(j&&d<dist[j-1])j--;
  int cap=user_settings[NS_LOW]?2:4;
  if(j>=cap)continue;
  if(view_light_count<cap)view_light_count++;
  for(int k=view_light_count-1;k>j;k--){view_lights[k]=view_lights[k-1];dist[k]=dist[k-1];}
  view_lights[j]=l;dist[j]=d;
 }
}
/* Face-space contact occlusion: nearby opaque neighbours darken corners.
 * Continuous weights avoid seams when sampling the same geometric edge. */
static int cinema_opaque(int b){
 return b>0&&b!=28&&!water(b)&&b!=45&&b!=55&&b!=67&&!(b>=30&&b<=37)&&!(b>=46&&b<=53)&&!(b>=80&&b<128);
}
static float cinema_ao(V p,Hit h,int sign){
 int at[3]={h.x,h.y,h.z};at[h.axis]+=sign;
 int a=h.axis==0?2:0,b=h.axis==1?2:1;
 float coord[3]={p.x,p.y,p.z};
 float u=vf_vis_unit(coord[a]-(a==0?h.x:a==1?h.y:h.z));
 float v=vf_vis_unit(coord[b]-(b==0?h.x:b==1?h.y:h.z));
 int da=u<.5f?-1:1,db=v<.5f?-1:1;
 float wa=1-vf_vis_ease(fminf(u,1-u)*2.8f),wb=1-vf_vis_ease(fminf(v,1-v)*2.8f);
 if(wa<=0&&wb<=0)return 1;
 at[a]+=da;int one=cinema_opaque(voxel(at[0],at[1],at[2]));
 at[b]+=db;int corner=cinema_opaque(voxel(at[0],at[1],at[2]));
 at[a]-=da;int two=cinema_opaque(voxel(at[0],at[1],at[2]));
 return 1-fminf(.45f,.22f*(one*wa+two*wb)+.15f*(corner||(one&&two))*wa*wb);
}
static uint32_t cinema_sky(const VFVisualSky *sky,VFVisualRGB row,V d){
 if(!sky->depths&&!sky->overcast){
  float length=sqrtf(dot(d,d));float up=vf_vis_unit(d.y/length);
  float tint=vf_vis_ease(up)*sky->daylight*.42f;
  row=vf_vis_mix(row,(VFVisualRGB){.18f,.46f,.72f},tint);
  if(sky->sun_y>0&&sky->sun_y<.52f){
   float sun=(sky->sun_x*d.x+sky->sun_y*d.y+sky->sun_z*d.z)/length;
   float halo=vf_vis_ease((sun-.76f)/.24f)*(1-vf_vis_ease(sky->sun_y/.52f))*.34f;
   row=vf_vis_mix(row,(VFVisualRGB){1,.72f,.42f},halo);
  }
 }
 return vf_sky_ray(sky,row,d.x,d.y,d.z);
}
static uint32_t browser_surface(const VFVisualSky *sky,V o,V d,Hit h){
 float length2=dot(d,d),distance2=h.t*h.t*length2;
 if(distance2>=view_far*view_far)return vf_vis_pack(sky->fog);
 V p={o.x+h.t*d.x,o.y+h.t*d.y,o.z+h.t*d.z};
 int b=h.block,sign=(h.axis==0?d.x:h.axis==1?d.y:d.z)<0?1:-1;
 V n={h.axis==0?(float)sign:0,h.axis==1?(float)sign:0,h.axis==2?(float)sign:0};
 float u=h.axis==0?p.z:p.x,v=h.axis==1?p.z:-p.y;
 int crop=b==30||(b>=33&&b<=37);
 VFTextureDerivatives footprint=view_derivatives(d,h);
 if(crop){u=p.x;v=1-fracf(p.y)/(b>=35?.4f:.85f);}
 float lod=view_lod(footprint,crop?0:h.axis==0?2:0,h.axis==1&&!crop?2:1,1,crop?(b>=35?2.5f:1/.85f):1);
 float distance=h.t*sqrtf(length2);
 int layer=atlas_layer(b,h.axis,sign);
 uint32_t c=atlas_sample(layer,u,v,lod);
 VFVisualRGB raw=vf_vis_rgb(c>>16&255,c>>8&255,c&255),result;
 float time=(float)fmod(state.time,4096.);
 if(b==45||b==55){
  float k=b==55?.38f+.62f*vf_vis_ease((fabsf(sinf(p.y*32))-.15f)/.65f):vf_vis_ease((fracf(p.y)-.48f)/.26f);
  result=vf_vis_mix((VFVisualRGB){.96f,.43f,.12f},(VFVisualRGB){1,.90f,.57f},k);
 }else if(b==59){
  float x=p.x*.61f+time*.03f,z=p.z*.61f-time*.015f,warp=sinf(x*1.73f+z*2.35f+time*.84f)*.09f;
  c=atlas_sample(49,x+warp,z-warp*.75f,view_lod(footprint,0,2,.61f,.61f));
  raw=vf_vis_rgb(c>>16&255,c>>8&255,c&255);
  float q=.65f+sinf(x*2.6f-z*2.15f+time*.7f)*.14f;
  result=vf_vis_mix((VFVisualRGB){raw.r*.82f,raw.g*.82f,raw.b*.82f},(VFVisualRGB){raw.r+.11f,raw.g+.08f,raw.b+.019f},q);
 }else{
  if(layer==21){
   if(b==20)raw=vf_vis_mix(raw,(VFVisualRGB){.87f,.86f,.72f},.46f);
   if(b==22){raw.r*=1.05f;raw.g*=.82f;raw.b*=.72f;}
   if(b==24)raw=vf_vis_mix(raw,(VFVisualRGB){.57f,.34f,.40f},.48f);
   c=vf_vis_pack(raw);
  }
  if(b==130)c=vf_vis_pack(vf_vis_mix((VFVisualRGB){.27f,.20f,.16f},(VFVisualRGB){.83f,.54f,.35f},raw.r));
  if(b==129)c=vf_vis_pack(vf_vis_mix((VFVisualRGB){.43f,.33f,.18f},(VFVisualRGB){.90f,.77f,.50f},raw.r));
  float shelter=view_quality>0&&!sky->depths&&height_at(p.x+n.x*.12f,p.z+n.z*.12f)>p.y+1.4f?.62f:1.f,shade=1.f;
  if(view_quality>0&&!sky->depths&&sky->sun_y>.03f&&n.x*sky->sun_x+n.y*sky->sun_y+n.z*sky->sun_z>0){
   float shadow=1.f,x=p.x+n.x*.08f,y=p.y+n.y*.08f,z=p.z+n.z*.08f;
   for(int i=1;i<=(view_quality==1?4:8);i++){
    float t=i*2.f;
    int height=height_at(x+sky->sun_x*t,z+sky->sun_z*t);
    float visibility=y+sky->sun_y*t-height+.5f;
    if(visibility<=0){shadow=0;break;}
    if(visibility<1.2f)shadow=fminf(shadow,vf_vis_ease(visibility/1.2f));
   }
   shade=.22f+.78f*shadow;
  }
  V light_n=n;
#ifndef VF_VITA
  if(view_quality>=2&&!crop&&b!=67){
   const float e=1.f/32;
   float along=(view_brightness(atlas_sample(layer,u-e,v,lod))-view_brightness(atlas_sample(layer,u+e,v,lod)))*.48f;
   float across=(view_brightness(atlas_sample(layer,u,v-e,lod))-view_brightness(atlas_sample(layer,u,v+e,lod)))*.48f;
   if(h.axis==0)light_n.z+=along;else light_n.x+=along;
   if(h.axis==1)light_n.z+=across;else light_n.y+=across;
   float a=1.f/sqrtf(dot(light_n,light_n));light_n=(V){light_n.x*a,light_n.y*a,light_n.z*a};
  }
#endif
  float warmth=0;
  for(int j=0;j<view_light_count;j++){
   VFWorldLight light=view_lights[j];V del={light.p.x-p.x,light.p.y-p.y,light.p.z-p.z};float dd=dot(del,del);
   if(dd>=light.radius*light.radius)continue;
   float len=sqrtf(dd);warmth+=vf_sky_warm(len,light.radius,dot(light_n,del)/fmaxf(.01f,len));
  }
  VFVisualRGB light=vf_sky_light(sky,0,0,0,shelter,shade);
  float ambient_scale=sky->depths?(.64f+.36f*vf_vis_unit(n.y*.5f+.5f))/.82f:(.50f+.50f*vf_vis_unit(n.y*.5f+.5f))/.75f;
  if(view_quality>=3&&!crop&&b!=67&&distance<24)ambient_scale*=1-(1-cinema_ao(p,h,sign))*(1-vf_vis_ease((distance-12)/12));
  float direct=sky->depths?fmaxf(0,-.43f*light_n.x+.67f*light_n.y-.28f*light_n.z)*.32f:
    fmaxf(0,light_n.x*sky->sun_x+light_n.y*sky->sun_y+light_n.z*sky->sun_z)*shade*sky->daylight;
  direct*=1.15f;
  light.r=light.r*ambient_scale+sky->sun_color.r*direct;
  light.g=light.g*ambient_scale+sky->sun_color.g*direct;
  light.b=light.b*ambient_scale+sky->sun_color.b*direct;
  result=vf_sky_tone(c,light,warmth);
  if(view_quality>=3&&!crop&&b!=67){
   /* Material response and warm/cool cinematic grading. The original modes
      retain their exact prior pixels. Avoid a second ray for the highlight. */
   float nv=fmaxf(0,-dot(light_n,d)/sqrtf(length2));
   if(!sky->depths&&sky->sun_y>.03f&&!sky->overcast){
    float ndl=fmaxf(0,light_n.x*sky->sun_x+light_n.y*sky->sun_y+light_n.z*sky->sun_z);
    float sunview=-(sky->sun_x*d.x+sky->sun_y*d.y+sky->sun_z*d.z)/sqrtf(length2);
    float sparkle=vf_vis_unit(2*ndl*nv-sunview);
    sparkle*=sparkle;sparkle*=sparkle;sparkle*=sparkle;
    float metal=(b>=8&&b<=13)||b==54||b==129||b==130?.24f:.055f;
    float spec=sparkle*metal*shade*sky->daylight*ndl;
    result.r+=spec*sky->sun_color.r;result.g+=spec*sky->sun_color.g;result.b+=spec*sky->sun_color.b;
   }
   float gray=result.r*.25f+result.g*.55f+result.b*.20f;
   float gain=1.09f-.09f*vf_vis_ease(distance/24);
   result.r=gray+(result.r-gray)*gain;result.g=gray+(result.g-gray)*gain;result.b=gray+(result.b-gray)*gain;
   float contrast=.035f*(1-vf_vis_ease(distance/32));
   result.r+=(result.r-.5f)*contrast;result.g+=(result.g-.5f)*contrast;result.b+=(result.b-.5f)*contrast;
  }
  if(b==58||b==60||b==61||b==64){
   float a=vf_vis_ease(((b==60?raw.g:raw.r)-.43f)/.40f)*.96f;
   float pulse=.93f+.07f*sinf(time*(b==60?1.8f:1.04f)+p.x*.69f);
   result=vf_vis_mix(result,(VFVisualRGB){raw.r*pulse,raw.g*pulse,raw.b*pulse},a);
  }
 }
 return vf_vis_pack(vf_vis_mix(result,sky->fog,vf_sky_fog(distance,view_far,.43f)));
}
static uint32_t browser_translucent(const VFVisualSky *sky,V o,V d,Hit h,uint32_t background){
 V p={o.x+h.t*d.x,o.y+h.t*d.y,o.z+h.t*d.z};
 float inv=1/sqrtf(dot(d,d)),time=(float)fmod(state.time,4096.);
 VFVisualRGB raw;
 float alpha;
 if(water(h.block)){
  float cosine=fabsf((h.axis==0?d.x:h.axis==1?d.y:d.z)*inv),fres=(1-cosine)*(1-cosine)*(1-cosine);
  uint32_t tex=atlas_sample(16,p.x*.53f+time*.022f,p.z*.53f-time*.012f,view_lod(view_derivatives(d,h),0,2,.53f,.53f));
  float tinted=vf_vis_ease(((float)(tex>>16&255)/255-.43f)/.15f)*(1-fres);
  float wave=sinf(p.x*1.7f+time*1.2f+sinf(p.z*1.1f-time*.7f))*cosf(p.z*1.4f-time*.8f)*.015f;
  raw=vf_vis_mix((VFVisualRGB){.105f,.32f,.34f},vf_vis_mix(sky->fog,(VFVisualRGB){.51f,.68f,.70f},.62f),.19f+fres*.60f);
  raw.r=(raw.r+tinted*.037f+wave)*(.32f+.68f*sky->daylight);
  raw.g=(raw.g+tinted*.052f+wave)*(.38f+.62f*sky->daylight);
  raw.b=(raw.b+tinted*.045f+wave)*(.55f+.45f*sky->daylight);
  alpha=.65f;
  if(view_quality>=3&&h.axis==1){
   /* Two low-frequency waves perturb the water normal. A bounded analytic
      sky reflection and sun specular lobe need no extra raycasts. */
   float nx=.095f*cosf(p.x*1.7f+time*1.2f)+.035f*cosf(p.z*2.7f-time*.9f);
   float nz=.095f*sinf(p.z*1.4f-time*.8f)+.035f*sinf(p.x*2.1f+time*.5f);
   float ni=1/sqrtf(1+nx*nx+nz*nz);V wn={nx*ni,ni,nz*ni};
   float nd=dot(d,wn)*inv,fr=1-vf_vis_unit(fabsf(nd));fr=fr*fr*fr;
   VFVisualRGB reflected=vf_vis_mix(sky->horizon,sky->zenith,vf_vis_unit(fabsf(d.y*inv)*.8f));
   VFVisualRGB waterbody=vf_vis_mix((VFVisualRGB){.045f,.24f,.32f},(VFVisualRGB){.12f,.58f,.57f},.33f+.38f*tinted);
   float ripple=nx*.32f+nz*.23f;
   waterbody.r=(waterbody.r+ripple*.64f)*(.32f+.68f*sky->daylight);
   waterbody.g=(waterbody.g+ripple)*(.38f+.62f*sky->daylight);
   waterbody.b=(waterbody.b+ripple)*(.55f+.45f*sky->daylight);
   raw=vf_vis_mix(waterbody,raw,.20f);
   raw=vf_vis_mix(raw,reflected,.12f+.55f*fr);
   alpha=.76f;
   float spec=vf_vis_unit(2*(sky->sun_x*wn.x+sky->sun_y*wn.y+sky->sun_z*wn.z)*(-nd)+(sky->sun_x*d.x+sky->sun_y*d.y+sky->sun_z*d.z)*inv);
   spec*=spec;spec*=spec;spec*=spec;spec*=spec;spec*=spec;
   if(sky->sun_y>0&&!sky->depths&&!sky->overcast){float gain=spec*sky->daylight*.64f;raw.r+=gain;raw.g+=gain*.88f;raw.b+=gain*.68f;}
   /* Shoreline foam is local and fades away from the adjacent bank. */
   if(h.t/inv<24){
    float fx=fracf(p.x),fz=fracf(p.z);float foam=0;
    if(cinema_opaque(voxel(h.x-1,h.y,h.z)))foam=fmaxf(foam,1-vf_vis_ease(fx*7));
    if(cinema_opaque(voxel(h.x+1,h.y,h.z)))foam=fmaxf(foam,1-vf_vis_ease((1-fx)*7));
    if(cinema_opaque(voxel(h.x,h.y,h.z-1)))foam=fmaxf(foam,1-vf_vis_ease(fz*7));
    if(cinema_opaque(voxel(h.x,h.y,h.z+1)))foam=fmaxf(foam,1-vf_vis_ease((1-fz)*7));
    foam*=.19f+.13f*vf_vis_ease((wave+.015f)/.03f);
    raw=vf_vis_mix(raw,(VFVisualRGB){.71f,.82f,.79f},foam*sky->daylight);alpha+=foam*.20f;
   }
  }
  raw=vf_vis_mix(raw,sky->fog,vf_sky_fog(h.t/inv,view_far,.53f));
 }else{
  float u=fracf(h.axis==0?p.z:p.x),v=fracf(h.axis==1?p.z:-p.y);
  float edge=1-vf_vis_ease((fminf(fminf(u,1-u),fminf(v,1-v))-.008f)/.037f);
  float cosine=fabsf((h.axis==0?d.x:h.axis==1?d.y:d.z)*inv),fres=(1-cosine)*(1-cosine)*(1-cosine);
  uint32_t tex=atlas_sample(30,u,v,view_lod(view_derivatives(d,h),h.axis==0?2:0,h.axis==1?2:1,1,1));
  float etch=vf_vis_ease(((float)(tex>>16&255)/255-.72f)/.08f)*(1-edge);
  raw=vf_vis_mix(vf_vis_mix((VFVisualRGB){.54f,.72f,.72f},(VFVisualRGB){.81f,.87f,.78f},etch),(VFVisualRGB){.54f,.73f,.71f},edge);
  float s=.32f+.68f*sky->daylight;
  float reflect=(sky->sun_x*d.x+sky->sun_y*d.y+sky->sun_z*d.z)-
   2*(h.axis==0?sky->sun_x*d.x:h.axis==1?sky->sun_y*d.y:sky->sun_z*d.z);
  float highlight=powf(fmaxf(0,reflect*inv),72.f)*sky->daylight*.32f;
  raw.r=raw.r*s+highlight;raw.g=raw.g*s+highlight;raw.b=raw.b*s+highlight;
  alpha=.085f+edge*.49f+fres*.21f+etch*.19f;
 }
 return lerp_color(background,vf_vis_pack(raw),alpha);
}
