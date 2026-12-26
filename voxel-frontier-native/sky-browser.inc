/* Browser visual baseline: web/{sky,weather,app,render,depths}.js.
   C99; include after <stdint.h> and <math.h>. Per-frame vf_sky_prepare, then
   sample sky only when no terrain hit. Colors are normalized sRGB. */
typedef struct { float r,g,b; } VFVisualRGB;
typedef struct {
 VFVisualRGB zenith,shelf,horizon,fog,sun_color;
 float sun_x,sun_y,sun_z,daylight;
 int depths,overcast;
} VFVisualSky;
static inline float vf_vis_unit(float x){return x<0?0:x>1?1:x;}
static inline float vf_vis_ease(float x){x=vf_vis_unit(x);return x*x*(3-2*x);}
static inline VFVisualRGB vf_vis_mix(VFVisualRGB a,VFVisualRGB b,float t){
 return (VFVisualRGB){a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};
}
static inline VFVisualRGB vf_vis_rgb(unsigned r,unsigned g,unsigned b){
 return (VFVisualRGB){r/255.f,g/255.f,b/255.f};
}
static inline uint32_t vf_vis_pack(VFVisualRGB x){
 return UINT32_C(0xff000000)|((uint32_t)(vf_vis_unit(x.r)*255.f+.5f)<<16)|
 ((uint32_t)(vf_vis_unit(x.g)*255.f+.5f)<<8)|(uint32_t)(vf_vis_unit(x.b)*255.f+.5f);
}
/* Input biome IDs match landscape.inc; weather 0=clear, otherwise precip.
   Browser uses the forest chart for an unknown biome (including numeric 0). */
static inline VFVisualSky vf_sky_prepare(double time,int weather,int dimension,int biome){
 static const unsigned char regional[9][3][3]={
  {{53,119,122},{133,173,149},{161,183,154}},
  {{65,132,131},{146,184,158},{184,190,152}},
  {{53,119,122},{133,173,149},{161,183,154}},
  {{59,127,137},{177,177,154},{221,182,129}},
  {{62,128,134},{168,176,145},{216,188,140}},
  {{63,135,138},{153,185,158},{194,196,157}},
  {{86,123,147},{182,166,172},{207,180,167}},
  {{73,127,158},{163,186,190},{194,211,213}},
  {{48,113,139},{118,164,168},{159,183,173}}
 };
 static const unsigned char night[3][3]={{13,24,46},{23,38,61},{35,52,68}},
  dusk[3][3]={{53,72,105},{141,104,121},{220,153,107}},
  dawn[3][3]={{60,73,109},{151,118,136},{240,169,123}},
  storm[3][3]={{66,83,98},{110,130,131},{148,159,153}};
 if((unsigned)biome>=9)biome=0;
 double clock=fmod(time,600.);if(clock<0)clock+=600.;
 double unit=.01047197551196597746,phase=clock*unit;
 float sx=(float)cos(phase),sy=(float)sin(phase),inv=.96296402f; /* 1/hypot(1,.28) */
 VFVisualSky s={0};
 s.sun_x=sx*inv;s.sun_y=sy*inv;s.sun_z=.28f*inv;
 s.sun_color=vf_vis_mix((VFVisualRGB){1,.48f,.21f},(VFVisualRGB){1,.91f,.72f},vf_vis_ease((s.sun_y-.08f)/.57f));
 s.depths=!!dimension;s.overcast=!!weather&&biome!=3&&!s.depths;
 if(s.depths){
  s.zenith=vf_vis_rgb(22,20,32);s.shelf=vf_vis_rgb(54,34,49);
  s.horizon=vf_vis_rgb(96,47,47);s.fog=(VFVisualRGB){.245f,.121f,.113f};s.daylight=.70f;return s;
 }
 s.daylight=fmaxf(.045f,vf_vis_unit(.47f+.62f*sy))*(s.overcast?.73f:1.f);
 phase=(floor(clock*4.)/4.)*unit;
 sy=(float)sin(phase);
 const unsigned char (*twilight)[3]=cos(phase)>=0?dawn:dusk;
 float day=vf_vis_ease((sy+.14f)/.64f),edge=(1-vf_vis_ease(fabsf(sy)/.42f))*.83f;
 VFVisualRGB c[3];
 for(int i=0;i<3;i++){
  const unsigned char *n=night[i],*d=regional[biome][i],*e=twilight[i],*w=storm[i];
  VFVisualRGB N=vf_vis_rgb(n[0],n[1],n[2]);
  c[i]=vf_vis_mix(vf_vis_mix(N,vf_vis_rgb(d[0],d[1],d[2]),day),vf_vis_rgb(e[0],e[1],e[2]),edge);
  if(s.overcast)c[i]=vf_vis_mix(c[i],vf_vis_mix(N,vf_vis_rgb(w[0],w[1],w[2]),vf_vis_ease(day)),.76f);
 }
 s.zenith=c[0];s.shelf=c[1];s.horizon=s.fog=c[2];return s;
}
static inline VFVisualRGB vf_sky_row(const VFVisualSky *s,float screen_y){
 if(s->depths){
  if(screen_y<.48f)return vf_vis_mix(s->zenith,s->shelf,vf_vis_unit(screen_y/.48f));
  if(screen_y<.84f)return vf_vis_mix(s->shelf,s->horizon,vf_vis_unit((screen_y-.48f)/.36f));
  return vf_vis_mix(s->horizon,vf_vis_rgb(62,31,29),vf_vis_unit((screen_y-.84f)/.16f));
 }
 if(screen_y<.57f)return vf_vis_mix(s->zenith,s->shelf,vf_vis_unit(screen_y/.57f));
 return vf_vis_mix(s->shelf,s->horizon,vf_vis_unit((screen_y-.57f)/.32f));
}
/* Pass camera ray (not necessarily unit) and a precomputed row. The discs
   are direction-anchored; radial approximation of the browser CSS glow. */
static inline uint32_t vf_sky_ray(const VFVisualSky *s,VFVisualRGB row,float dx,float dy,float dz){
 if(!s->depths&&!s->overcast){
  int moon=s->sun_y<0;float sign=moon?-1.f:1.f;
  float dot=sign*(s->sun_x*dx+s->sun_y*dy+s->sun_z*dz);
  float norm=dx*dx+dy*dy+dz*dz;
  if(dot>0&&dot*dot>norm*.983f){
   float rank=1-dot/sqrtf(norm);
   VFVisualRGB shade=moon?vf_vis_rgb(158,174,184):vf_vis_rgb(243,202,134);
   if(rank<=.00094f)row=vf_vis_mix(moon?vf_vis_rgb(224,229,215):vf_vis_rgb(255,245,206),shade,vf_vis_unit(rank/.00094f));
   else row=vf_vis_mix(row,moon?vf_vis_rgb(203,217,220):vf_vis_rgb(255,218,160),vf_vis_ease((.0085f-rank)/.00756f)*(moon?.19f:.29f));
  }
 }
 return vf_vis_pack(row);
}
/* Browser solid-block shader. Call each frame/table normal with shelter
   .62 when roof height > sample y+1.4, otherwise 1; sunlight is 0..1.
   Caller can pass normal-facing local warm scalar as returned below. */
static inline VFVisualRGB vf_sky_light(const VFVisualSky *s,float nx,float ny,float nz,float shelter,float sunlight){
 float face=vf_vis_unit(ny*.5f+.5f);
 VFVisualRGB ambient;
 float direct;
 if(s->depths){
  float a=.64f+.36f*face;ambient=(VFVisualRGB){.36f*a,.29f*a,.45f*a};
  direct=fmaxf(0,-.43f*nx+.67f*ny-.28f*nz)*.32f*1.15f;
 }else{
  float a=(.50f+.50f*face)*shelter;
  ambient=vf_vis_mix((VFVisualRGB){.045f,.065f,.13f},(VFVisualRGB){.36f,.43f,.48f},s->daylight);
  ambient.r*=a;ambient.g*=a;ambient.b*=a;
  direct=fmaxf(0,nx*s->sun_x+ny*s->sun_y+nz*s->sun_z)*sunlight*s->daylight*1.15f;
 }
 return (VFVisualRGB){ambient.r+s->sun_color.r*direct,ambient.g+s->sun_color.g*direct,ambient.b+s->sun_color.b*direct};
}
static inline float vf_sky_warm(float d,float radius,float normal_dot){
 float a=fmaxf(0,1-d/radius);
 return a*a*(.45f+.55f*fmaxf(0,normal_dot))*2.6f;
}
static inline float vf_sky_fog(float distance,float far_dist,float start){
 return vf_vis_ease((distance-far_dist*start)/(far_dist*(1-start)));
}
/* Small read-only lookup tables after initialization. This makes the exact
   original gamma/reinhard curve practical at per-pixel raycaster rates. */
static float vf_vis_linear[256],vf_vis_gamma[4097];
static inline void vf_sky_init(void){
 for(int i=0;i<256;i++)vf_vis_linear[i]=powf(i/255.f,2.2f);
 for(int i=0;i<=4096;i++)vf_vis_gamma[i]=powf(i/4096.f,1.f/2.2f);
}
static inline float vf_vis_tonemap(unsigned srgb,float light){
 float x=vf_vis_linear[srgb]*light,z=x/(x+.34f)*4096;
 if(z<1)return powf(x/(x+.34f),1.f/2.2f);
 if(z>=4096)return 1;
 unsigned n=(unsigned)z;
 return vf_vis_gamma[n]+(vf_vis_gamma[n+1]-vf_vis_gamma[n])*(z-n);
}
static inline VFVisualRGB vf_sky_tone(uint32_t color,VFVisualRGB light,float warmth){
 return (VFVisualRGB){vf_vis_tonemap((color>>16)&255,light.r+warmth),
  vf_vis_tonemap((color>>8)&255,light.g+warmth*.62f),
  vf_vis_tonemap(color&255,light.b+warmth*.27f)};
}
