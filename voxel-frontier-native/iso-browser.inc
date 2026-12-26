/* Software port of web/render-map.js. No tile transforms/OpenGL at runtime.
 * It samples the normal chunk/revision view; input, terrain and server stay
 * in ordinary world coordinates.  Face IDs follow painter visibility. */
typedef struct {float x,y;} VFISOPoint;
typedef struct {float a,b,c,ox,oy;V p;int layer,under,cap,lo;} VFISOCamera;
typedef struct {V p,u,v; signed char axis,sign;} VFISOPick;
typedef struct {V p; VFISOPoint screen; int type,order;} VFISOActor;
typedef struct {VFISOPoint p;float radius;} VFISOLight;

enum { ISO_MAX_PICK=8192, ISO_MAX_LIGHT=48 };
static int iso_ready,iso_count,iso_lights;
static uint64_t iso_last;
static VFISOCamera iso_camera;
static VFISOPick iso_pick[ISO_MAX_PICK];
static uint16_t iso_pixel[SW*SH];
static VFISOLight iso_glow[ISO_MAX_LIGHT];
static float iso_pointer_x,iso_pointer_y,iso_old_yaw,iso_old_pitch;
static int iso_pointer;

static const uint32_t iso_colors[73]={
 [1]=0x799c55,[2]=0x89674d,[3]=0x657174,[4]=0xad7b50,[5]=0x488951,
 [6]=0xc5ab6f,[7]=0xb68b5c,[8]=0x717877,[9]=0x464c4d,[10]=0xa3867e,
 [11]=0xb1a274,[12]=0x61acb1,[13]=0xab8165,[14]=0x736562,[15]=0xa87d59,
 [16]=0x477f99,[17]=0xc6d9d6,[18]=0x427763,[19]=0x799353,[20]=0xbdac85,
 [21]=0x77a451,[22]=0x8a6743,[23]=0x83945a,[24]=0x9d695e,[25]=0xc87c98,
 [26]=0xcba276,[27]=0x678a87,[28]=0x689eaa,[29]=0x78b78e,[30]=0xbbac56,
 [31]=0xac783b,[32]=0x896b46,[33]=0x8a9e51,[34]=0x80965e,[45]=0xf6c563,
 [54]=0xc5ac80,[55]=0xf9ce79,[56]=0x898184,[57]=0x817176,[58]=0xbe7956,
 [59]=0xc05d43,[60]=0xac7b5d,[61]=0xd29765,[62]=0x7f6463,[63]=0x795147,
 [64]=0xad8a67,[65]=0x65875d,[66]=0x739066,[67]=0x699953,[68]=0x765743,
 [69]=0x94704d,[70]=0xd6c4a2,[71]=0xc08054,[72]=0xbb8890
};
static V iso_add(V a,V b){return (V){a.x+b.x,a.y+b.y,a.z+b.z};}
static V iso_mul(V a,float b){return (V){a.x*b,a.y*b,a.z*b};}
static int iso_shape(int b){return b>=80&&b<128&&(b-80)%8!=7;}
static int iso_door(int b){return b>=46&&b<=53;}
static int iso_part(int b){return iso_door(b)||(iso_shape(b)&&(b-80)%8!=2);}
static int iso_base(int b){static const int b0[]={3,7,69,70,71,72};return iso_shape(b)?b0[(b-80)/8]:b;}
static int iso_leaf(int b){return b==5||b==18||b==21||b==23||b==25;}
static int iso_log(int b){return b==4||b==20||b==22||b==24||b==68;}
static int iso_crop(int b){return b==30||(b>=33&&b<=37);}
static int iso_small(int b){return b==45||b==55||iso_crop(b);}
static int iso_solid(int b){return b>0&&(!(b>=80&&b<128)||iso_shape(b))&&!water(b)&&b!=59&&b!=67&&!iso_small(b);}
static float iso_height(int b){return water(b)?(b==16?.94f:(45-b)/9.f):b==59?.88f:iso_small(b)?(iso_crop(b)?.58f:.78f):1.f;}
static int iso_exposed(int a,int b){return !b||iso_small(b)||iso_part(b)||(!water(a)&&water(b))||(b==28&&a!=28);}
static int iso_layer(int b,int axis){
 b=iso_base(b);
 if(b==68)return axis==1?59:58;
 if(b>=69&&b<=72)return b-9;
 if(water(b))return 16;
 if(b==1)return axis==1?1:20;
 if(iso_log(b)&&axis==1)return 21;
 if(b==15)return axis==1?40:axis==2?41:42;
 if(b==14&&axis!=1)return axis==2?14:8;
 if(b==54)return 45;
 if(b>=46&&b<=53)return b>=50?44:43;
 if(b>=56&&b<=67)return b-10;
 if(b>=20&&b<=37)return b+2;
 return b<20?b:7;
}

static VFISOCamera iso_make_camera(V p){
 /* Native renders to half-size, then SDL upscales to the logical sheet. */
 float a=clip(fminf(SW,SH)*2.f/19.f,16,34)*.5f;
 int layer=(int)floorf(p.y+.04f),hi=SDL_min(63,layer+8),under=0;
 for(int y=layer+2;y<=hi;y++){
  int b=voxel((int)floorf(p.x),y,(int)floorf(p.z));
  if(iso_solid(b)&&!iso_leaf(b)&&!iso_log(b)){under=1;break;}
 }
 return (VFISOCamera){a,a*.50f,a*.90f,SW*.50f,SH*.54f,p,layer,under,under?layer+1:hi,SDL_max(0,layer-7)};
}
static VFISOPoint iso_project(const VFISOCamera *c,V p){
 const float x=p.x-c->p.x,z=p.z-c->p.z;
 return (VFISOPoint){c->ox+(x+z)*c->a,c->oy+(x-z)*c->b-(p.y-c->p.y)*c->c};
}
static V iso_unproject(const VFISOCamera *c,float x,float y,float world_y){
 const float sum=(x-c->ox)/c->a,diff=(y-c->oy+(world_y-c->p.y)*c->c)/c->b;
 return (V){c->p.x+(sum+diff)*.5f,world_y,c->p.z+(sum-diff)*.5f};
}
static int iso_ceiling(const VFISOCamera *c,int x,int z){
 if(c->under)return c->cap;
 float nearby=fmaxf(fabsf(x+.5f-c->p.x),fabsf(z+.5f-c->p.z));
 return SDL_min(c->cap,c->layer+1+SDL_max(0,(int)floorf((nearby-2.5f)*1.75f)));
}
static int iso_inside(VFISOPoint o,VFISOPoint a,VFISOPoint b,float px,float py,float *s,float *t){
 float ax=a.x-o.x,ay=a.y-o.y,bx=b.x-o.x,by=b.y-o.y,det=ax*by-ay*bx;
 if(fabsf(det)<1e-5f)return 0;
 px-=o.x;py-=o.y;
 *s=(px*by-py*bx)/det;*t=(ax*py-ay*px)/det;
 return *s>=-1e-6f&&*s<=1.000001f&&*t>=-1e-6f&&*t<=1.000001f;
}
static void iso_line(VFISOPoint a,VFISOPoint b,uint32_t color){
 int n=(int)ceilf(fmaxf(fabsf(a.x-b.x),fabsf(a.y-b.y)));
 for(int i=0;i<=n;i++){
  float k=(float)i/(n?n:1);
  int x=(int)floorf(a.x+(b.x-a.x)*k),y=(int)floorf(a.y+(b.y-a.y)*k);
  if((unsigned)x<SW&&(unsigned)y<SH)frame[y*SW+x]=0xff000000u|color;
 }
}
static void iso_triangle(VFISOPoint a,VFISOPoint b,VFISOPoint c,uint32_t color,int pick,float alpha){
 int x0=SDL_max(0,(int)floorf(fminf(a.x,fminf(b.x,c.x))));
 int y0=SDL_max(0,(int)floorf(fminf(a.y,fminf(b.y,c.y))));
 int x1=SDL_min(SW-1,(int)ceilf(fmaxf(a.x,fmaxf(b.x,c.x))));
 int y1=SDL_min(SH-1,(int)ceilf(fmaxf(a.y,fmaxf(b.y,c.y))));
 for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
  float s,t;int j=y*SW+x;
  if(iso_inside(a,b,c,x+.5f,y+.5f,&s,&t)&&s+t<=1.0001f){
   frame[j]=alpha==1?(0xff000000u|color):lerp_color(frame[j],color,alpha);
   if(pick>=0)iso_pixel[j]=(uint16_t)pick;
  }
 }
}
static void iso_poly(VFISOPoint a,VFISOPoint b,VFISOPoint c,VFISOPoint d,uint32_t color,int pick){
 iso_triangle(a,b,c,color,pick,1);iso_triangle(a,c,d,color,pick,1);
}
static void iso_face(int id,V o,V u,V v,int axis,int sign,int partial,int selected){
 const VFISOCamera *c=&iso_camera;
 VFISOPoint p[4]={iso_project(c,o),iso_project(c,iso_add(o,u)),
  iso_project(c,iso_add(iso_add(o,u),v)),iso_project(c,iso_add(o,v))};
 int x0=SW,y0=SH,x1=-1,y1=-1;
 for(int j=0;j<4;j++){
  x0=SDL_min(x0,(int)floorf(p[j].x));x1=SDL_max(x1,(int)ceilf(p[j].x));
  y0=SDL_min(y0,(int)floorf(p[j].y));y1=SDL_max(y1,(int)ceilf(p[j].y));
 }
 x0=SDL_max(x0,0);x1=SDL_min(x1,SW-1);y0=SDL_max(y0,0);y1=SDL_min(y1,SH-1);
 if(x0>x1||y0>y1)return;
 float ax=p[1].x-p[0].x,ay=p[1].y-p[0].y,bx=p[3].x-p[0].x,by=p[3].y-p[0].y;
 const float det=ax*by-ay*bx;if(fabsf(det)<1e-5f)return;
 const float inv=1.f/det;
 int pick=0;
 if(iso_count+1<ISO_MAX_PICK){pick=++iso_count;iso_pick[pick]=(VFISOPick){o,u,v,(signed char)axis,(signed char)sign};}
 const int b=water(id)?16:iso_base(id),layer=iso_layer(id,axis);
 const uint32_t color=b<73&&iso_colors[b]?iso_colors[b]:0x717877;
 const float alpha=partial?.89f:water(id)?.23f:iso_leaf(id)?.57f:id==1?.36f:.74f;
 const uint32_t tint=axis==0?0x1c2635:0x312124;
 const float strength=axis==0?.34f:axis==2?.12f:0;
 for(int y=y0;y<=y1;y++){
  float dy=y+.5f-p[0].y;
  for(int x=x0;x<=x1;x++){
   float dx=x+.5f-p[0].x,s=(dx*by-dy*bx)*inv,t=(ax*dy-ay*dx)*inv;
   if(s<0||t<0||s>1||t>1)continue;
   float a=s,d=t;
   if(partial){
    V q=iso_add(iso_add(o,iso_mul(u,s)),iso_mul(v,t));
    a=axis==0?q.z:q.x;d=axis==1?q.z:q.y;
   }
   uint32_t tex=atlas_sample(layer,a,d,4.f);
   uint32_t pix=lerp_color(color,tex,alpha*(tex>>24)/255.f);
   frame[y*SW+x]=strength>0?lerp_color(pix,tint,strength):pix;
   iso_pixel[y*SW+x]=(uint16_t)pick;
  }
 }
 if(selected)for(int j=0;j<4;j++)iso_line(p[j],p[(j+1)&3],0xffe596);
}

static int iso_occupy(int id,const int q[3]){
 if((unsigned)q[0]>1||(unsigned)q[1]>1||(unsigned)q[2]>1||!iso_shape(id))return 0;
 int s=(id-80)%8;
 if(s==2||(!q[1]&&s!=1))return 1;
 if(!q[1])return 0;
 switch(s){
 case 1:return 1;case 3:return q[0]==1;case 4:return q[0]==0;
 case 5:return q[2]==1;case 6:return q[2]==0;default:return 0;
 }
}
static unsigned iso_panel(int id,int axis,int sign,int k){
 int u=(axis+1)%3,v=(axis+2)%3;
 unsigned mask=0;
 for(int j=0;j<2;j++)for(int i=0;i<2;i++){
  int q[3];q[u]=i;q[v]=j;q[axis]=sign>0?k-1:k;
  if(!iso_occupy(id,q))continue;
  q[axis]+=sign;if(!iso_occupy(id,q))mask|=1u<<(i+j*2);
 }
 return mask;
}
/* Four lower states and their matching upper panels. Bounds match Go
 * doorBounds, the first-person rays, and the player collision tests. */
static void iso_door_box(int id,int x,int y,int z,V *lo,V *hi){
 int s=(id-46)%4,along=s==0||s==3;
 *lo=(V){x+(along?0.f:.04f),(float)y,z+(along?.04f:0.f)};
 *hi=(V){x+(along?1.f:.16f),y+1.f,z+(along?.16f:1.f)};
}
static void iso_draw_door(int id,int x,int y,int z,int cap,int right,int left,int selected){
 V lo,hi;iso_door_box(id,x,y,z,&lo,&hi);
 float w=hi.x-lo.x,h=hi.y-lo.y,d=hi.z-lo.z;
 /* The pane starts inside the cell on one axis. It only shares a face
  * with its neighbor on an actual outer cell boundary. */
 int neighbor_x=y<=right?voxel(x+1,y,z):0;
 int neighbor_z=y<=left?voxel(x,y,z-1):0;
 int n=y<cap?voxel(x,y+1,z):0;
 if(lo.z>z||iso_exposed(id,neighbor_z))
  iso_face(id,(V){lo.x,hi.y,lo.z},(V){w,0,0},(V){0,-h,0},2,-1,1,selected);
 if(hi.x<x+1.f||iso_exposed(id,neighbor_x))
  iso_face(id,(V){hi.x,hi.y,lo.z},(V){0,0,d},(V){0,-h,0},0,1,1,selected);
 if((id>=50||n!=id+4)&&iso_exposed(id,n))
  iso_face(id,(V){lo.x,hi.y,hi.z},(V){w,0,0},(V){0,0,-d},1,1,1,selected);
}
typedef struct { V p,u,v; float order; int ax,sg; } VFISOFacet;
static void iso_partial(int id,int x,int y,int z,int cap,int right,int left,int select){
 VFISOFacet faces[36];int count=0;
 for(int ax=0;ax<3;ax++){
  int sg=ax==2?-1:1,au=(ax+1)%3,av=(ax+2)%3;
  for(int plane=0;plane<=2;plane++){
   unsigned mask=iso_panel(id,ax,sg,plane);
   if(!mask)continue;
   if(plane==0||plane==2){
    int n=0;
    if(ax==0&&y<=right)n=voxel(x+1,y,z);
    else if(ax==1&&y<cap)n=voxel(x,y+1,z);
    else if(ax==2&&y<=left)n=voxel(x,y,z-1);
    mask &= ~(iso_solid(n)&&!iso_shape(n)&&!iso_door(n)&&n!=28?15u:iso_panel(n,ax,-sg,sg>0?0:2));
   }
   for(int j=0;j<2;j++)for(int i=0;i<2;i++){
    unsigned bit=1u<<(i+j*2);
    if(!(mask&bit))continue;
    int w=(i==0&&(mask&(bit<<1)))?2:1;
    unsigned row=(w==2?3u:1u)<<i;
    int h=(j==0&&(mask&(row<<2))==(row<<2))?2:1;
    mask &= ~(row<<(j*2));if(h==2)mask &= ~(row<<2);
    float o[3]={(float)x,(float)y,(float)z},u[3]={0,0,0},v[3]={0,0,0};
    o[ax]+=plane*.5f;o[au]+=i*.5f;o[av]+=j*.5f;u[au]=w*.5f;v[av]=h*.5f;
    const float order=o[0]-o[2]+o[1]+(u[0]-u[2]+u[1]+v[0]-v[2]+v[1])*.5f;
    VFISOFacet f={{o[0],o[1],o[2]},{u[0],u[1],u[2]},{v[0],v[1],v[2]},order,ax,sg};
    static const int rank[]={4,1,2};
    int at=count;while(at>0&&(order<faces[at-1].order||(order==faces[at-1].order&&rank[ax]<rank[faces[at-1].ax]))){faces[at]=faces[at-1];at--;}
    faces[at]=f;count++;
   }
  }
 }
 for(int j=0;j<count;j++)iso_face(id,faces[j].p,faces[j].u,faces[j].v,faces[j].ax,faces[j].sg,1,select);
}

static void iso_light_add(VFISOPoint p,float r){
 if(iso_lights<ISO_MAX_LIGHT)iso_glow[iso_lights++]=(VFISOLight){p,r};
}
static void iso_paint_lights(void){
 for(int i=0;i<iso_lights;i++){
  VFISOLight l=iso_glow[i];
  const int x0=SDL_max(0,(int)floorf(l.p.x-l.radius)),x1=SDL_min(SW-1,(int)ceilf(l.p.x+l.radius));
  const int y0=SDL_max(0,(int)floorf(l.p.y-l.radius)),y1=SDL_min(SH-1,(int)ceilf(l.p.y+l.radius));
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
   float dx=x+.5f-l.p.x,dy=y+.5f-l.p.y,t=(dx*dx+dy*dy)/(l.radius*l.radius);
   if(t<1)frame[y*SW+x]=lerp_color(frame[y*SW+x],0xffd182,(1-sqrtf(t))*.38f);
  }
 }
}
static VFISOPoint iso_ui(VFISOPoint p,float scale,float x,float y){return (VFISOPoint){p.x+x*scale,p.y+y*scale};}
static void iso_actor_box(VFISOPoint p,float s,float x,float y,float w,float d,float h,uint32_t c,int pick){
 VFISOPoint l=iso_ui(p,s,x-w,y),f=iso_ui(p,s,x,y+d),r=iso_ui(p,s,x+w,y);
 VFISOPoint tl=iso_ui(p,s,x-w,y-h),tf=iso_ui(p,s,x,y+d-h),tr=iso_ui(p,s,x+w,y-h),tb=iso_ui(p,s,x,y-h-d);
 iso_poly(l,f,tf,tl,lerp_color(0,c,.85f),pick);
 iso_poly(f,r,tr,tf,lerp_color(0,c,.67f),pick);
 iso_poly(tl,tb,tr,tf,c,pick);
}
static void iso_draw_actor(VFISOActor a,float yaw){
 float tile=iso_camera.a,v=tile*.83f;
 VFISOPoint p=a.screen;int type=a.type;
 if(type==5||type==7||type==17||type==18){
  uint32_t c=type==5?0xf6c471:type==7?0xf56853:type==17?0xf57e35:0xefca88;
  iso_poly(iso_ui(p,tile,0,-.32f),iso_ui(p,tile,.15f,-.18f),iso_ui(p,tile,0,-.06f),iso_ui(p,tile,-.15f,-.18f),c,-1);
  return;
 }
 const int human=type==0||type==1||type==6||(type>=8&&type<=12)||type==19;
 const uint32_t c=type==0?0x57a8a2:type==6?0xdca460:((type>=8&&type<=12)||type==19)?0x9b8cb2:type==2?0xd49a98:type==3?0xd4d0b8:type==1?0x889675:0xca7c67;
 int pick=-1;
 if(type&&iso_count+1<ISO_MAX_PICK){
  pick=++iso_count;iso_pick[pick]=(VFISOPick){{a.p.x,a.p.y+.75f,a.p.z},{0,0,0},{0,0,0},-1,0};
  float top=tile*(type==2||type==3?.78f:1.35f);
  int x0=SDL_max(0,(int)ceilf(p.x-tile*.32f)),x1=SDL_min(SW-1,(int)floorf(p.x+tile*.32f));
  int y0=SDL_max(0,(int)ceilf(p.y-top)),y1=SDL_min(SH-1,(int)floorf(p.y+tile*.10f));
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)iso_pixel[y*SW+x]=(uint16_t)pick;
  pick=-1; /* Bare silhouette is not the browser's hit box. */
 }
 for(int i=0;i<14;i++){
  float u=(float)i*6.2831853f/14.f,w=(float)(i+1)*6.2831853f/14.f;
  iso_triangle(p,iso_ui(p,v,cosf(u)*.58f,sinf(u)*.23f-.02f),iso_ui(p,v,cosf(w)*.58f,sinf(w)*.23f-.02f),0x19282a,-1,.37f);
 }
 if(human){
  iso_actor_box(p,v,-.17f,-.05f,.14f,.08f,.42f,0x404955,pick);
  iso_actor_box(p,v,.16f,-.05f,.14f,.08f,.42f,0x404955,pick);
  iso_actor_box(p,v,0,-.40f,.39f,.18f,.61f,c,pick);
  iso_actor_box(p,v,0,-1.03f,.30f,.15f,.41f,type==1?0x8f9b72:0xd8ad89,pick);
  iso_actor_box(p,v,0,-1.44f,.32f,.16f,.10f,type==0?0xabcfc1:((type>=8&&type<=12)||type==19)?0xceb477:0x705645,pick);
 }else{
  iso_actor_box(p,v,-.25f,-.05f,.12f,.08f,.25f,0x77685e,pick);
  iso_actor_box(p,v,.20f,-.04f,.12f,.08f,.24f,0x77685e,pick);
  iso_actor_box(p,v,-.02f,-.26f,.48f,.18f,.38f,c,pick);
  iso_actor_box(p,v,.33f,-.46f,.22f,.11f,.25f,c,pick);
 }
 if(!type){
  float x=sinf(yaw)+cosf(yaw),y=(sinf(yaw)-cosf(yaw))*.50f,l=hypotf(x,y);
  x/=l;y/=l;
  VFISOPoint a0=iso_ui(p,v,x*.83f,y*.54f),a1=iso_ui(p,v,x*.53f-y*.10f,y*.34f+x*.07f),a2=iso_ui(p,v,x*.53f+y*.10f,y*.34f-x*.07f);
  iso_triangle(a0,a1,a2,0xfff0ac,-1,1);
 }
}
static void iso_add_actor(VFISOActor actors[],int *n,V pos,int type){
 const VFISOCamera *c=&iso_camera;
 if(*n>=VF_ACTORS+2||fabsf(pos.y-c->p.y)>(c->under?2.f:10.f)||pos.y<c->lo||pos.y>c->cap+1)return;
 VFISOPoint p=iso_project(c,pos);
 if(p.x< -c->a||p.x>SW+c->a||p.y< -c->a||p.y>SH+3*c->a)return;
 int order=(int)floorf(pos.x)-(int)floorf(pos.z);
 int index=*n;
 while(index&&actors[index-1].order>order){actors[index]=actors[index-1];index--;}
 actors[index]=(VFISOActor){pos,p,type,order};(*n)++;
}

static void iso_world(float yaw){
 V cam={(float)state.x,(float)state.y,(float)state.z};
#ifndef VF_VITA
 if(zone==4&&coop_camera_ready)cam=(V){(float)coop_camera.x,(float)coop_camera.y,(float)coop_camera.z};
#endif
 iso_camera=iso_make_camera(cam);const VFISOCamera *c=&iso_camera;
 iso_count=iso_lights=0;memset(iso_pixel,0,sizeof(iso_pixel));
 uint32_t g0=state.dimension?0x2d2936:0x58706e,g1=state.dimension?0x28232f:0x9ba791;
 for(int y=0;y<SH;y++){
  uint32_t g=lerp_color(g0,g1,(float)y/SH);
  for(int x=0;x<SW;x++)frame[y*SW+x]=g;
 }
 int x0=minx+SPAN-1,x1=minx,z0=minz+SPAN-1,z1=minz;
 for(int i=0;i<8;i++){
  V q=iso_unproject(c,i&1?SW+c->a:-c->a,i&2?SH+c->a:-c->a,(float)(i&4?c->cap+1:c->lo));
  x0=SDL_min(x0,(int)floorf(q.x));x1=SDL_max(x1,(int)ceilf(q.x));
  z0=SDL_min(z0,(int)floorf(q.z));z1=SDL_max(z1,(int)ceilf(q.z));
 }
 x0=SDL_max(x0,minx);x1=SDL_min(x1,minx+SPAN-1);z0=SDL_max(z0,minz);z1=SDL_min(z1,minz+SPAN-1);
 VFISOActor actor[VF_ACTORS+2];int count=0,at=0;
 for(int n=0;n<state.actor_count&&n<VF_ACTORS;n++){const VFActor *a=&state.actors[n];iso_add_actor(actor,&count,(V){a->x,a->y,a->z},a->type);}
 if(state.fishing)iso_add_actor(actor,&count,(V){(float)state.bob_x,(float)state.bob_y,(float)state.bob_z},7);
 iso_add_actor(actor,&count,cam,0);
 for(int d=x0-z1;d<=x1-z0;d++){
  for(int x=SDL_max(x0,z0+d);x<=SDL_min(x1,z1+d);x++){
   int z=x-d;
   VFISOPoint base=iso_project(c,(V){x+.5f,0,z+.5f});
   if(base.x< -c->a||base.x>SW+c->a)continue;
   int ceil=iso_ceiling(c,x,z),right=iso_ceiling(c,x+1,z),left=iso_ceiling(c,x,z-1);
   if(base.y-(ceil+1)*c->c-c->b>SH||base.y-c->lo*c->c+c->b<0)continue;
   int ymin=SDL_max(c->lo,(int)floorf((base.y-SH-c->b)/c->c)-1);
   int ymax=SDL_min(ceil,(int)ceilf((base.y+c->b)/c->c)+1);
   for(int y=ymin;y<=ymax;y++){
    const int id=voxel(x,y,z);
    if(!id||(id>=80&&id<128&&!iso_shape(id)))continue;
    const int selected=state.target&&state.tx==x&&state.ty==y&&state.tz==z;
    if(iso_door(id)){iso_draw_door(id,x,y,z,ceil,right,left,selected);continue;}
    if(iso_part(id)){iso_partial(id,x,y,z,ceil,right,left,selected);continue;}
    const float h=iso_height(id);V p={(float)x,y+h,(float)z};
    const int a=y>=ceil||iso_exposed(id,voxel(x,y+1,z));
    const int b=y>left||iso_exposed(id,voxel(x,y,z-1));
    const int r=y>right||iso_exposed(id,voxel(x+1,y,z));
    if(b)iso_face(id,p,(V){1,0,0},(V){0,-h,0},2,-1,0,selected);
    if(r)iso_face(id,iso_add(p,(V){1,0,0}),(V){0,0,1},(V){0,-h,0},0,1,0,selected);
    if(a)iso_face(id,iso_add(p,(V){0,0,1}),(V){1,0,0},(V){0,0,-1},1,1,0,selected);
    if((a||b||r)&&(id==45||id==55))iso_light_add(iso_project(c,(V){x+.5f,y+h,z+.5f}),c->a*(id==55?2.8f:1.55f));
   }
  }
  while(at<count&&actor[at].order<=d)iso_draw_actor(actor[at++],yaw);
 }
 while(at<count)iso_draw_actor(actor[at++],yaw);
 float day=clip(.47f+.62f*sinf((float)fmod(state.time/600.,1.)*6.2831853f),.045f,1);
 if(state.weather==VF_RAIN||state.weather==VF_SNOW)day*=.73f;
 float dark=state.dimension?.18f:clip((1-day)*.46f,0,.42f);
 if(dark>.01f)for(int i=0;i<SW*SH;i++)frame[i]=lerp_color(frame[i],0x101930,dark);
 if((unsigned)slot<9&&state.bag[slot].count){
  int lantern=!strcmp(state.bag[slot].id,"expedition_lantern");
  if(lantern||!strcmp(state.bag[slot].id,"torch")){
   /* In the browser the held glow is appended after world lights and
      limited to the same total. */
   iso_light_add((VFISOPoint){c->ox,c->oy-c->c},c->a*(lantern?3.f:1.8f));
  }
 }
 iso_paint_lights();
 iso_ready=1;
}

static int iso_pick_point(float px,float py,V *out){
 if(!iso_ready||px<0||py<0||px>=SW||py>=SH)return 0;
 int ix=(int)px,iy=(int)py,owner=iso_pixel[iy*SW+ix];
 if(!owner){*out=iso_unproject(&iso_camera,px,py,(float)state.y);return 1;}
 const VFISOPick f=iso_pick[owner];
 if(f.axis<0){*out=f.p;return 1;}
 VFISOPoint a=iso_project(&iso_camera,f.p),b=iso_project(&iso_camera,iso_add(f.p,f.u)),c=iso_project(&iso_camera,iso_add(f.p,f.v));
 float s=0,t=0;
 /* Use the same sample position as the painter's pixel center. */
 if(!iso_inside(a,b,c,ix+.5f,iy+.5f,&s,&t))return 0;
 float eps=.004f,us=hypotf(hypotf(f.u.x,f.u.y),f.u.z),vs=hypotf(hypotf(f.v.x,f.v.y),f.v.z);
 s=clip(s,eps/us,1-eps/us);t=clip(t,eps/vs,1-eps/vs);
 V w=iso_add(iso_add(f.p,iso_mul(f.u,s)),iso_mul(f.v,t));
 if(f.axis==0)w.x-=f.sign*eps;
 else if(f.axis==1)w.y-=f.sign*eps;
 else w.z-=f.sign*eps;
 *out=w;return 1;
}
static int iso_aim(float px,float py,float eye,float *yaw,float *pitch){
 V point;
 if(!iso_pick_point(px,py,&point))return 0;
 float x=point.x-(float)state.x,z=point.z-(float)state.z,dd=hypotf(x,z);
 if(dd<.05f)return 0;
 *yaw=atan2f(x,z);*pitch=clip(atan2f(point.y-(float)state.y-eye,dd),-1.52f,1.52f);return 1;
}
static void iso_move(VFInput *i){
 const float k=.7071067811865475f,s=sinf(i->yaw),c=cosf(i->yaw);
 float f=(i->forward+i->strafe)*k,r=(i->strafe-i->forward)*k;
 i->forward=clip(s*r+c*f,-1,1);i->strafe=clip(c*r-s*f,-1,1);
}
