/* Renderer-only props and bounded foliage particles, matching web 3D.
 * Eye/iso browser modes deliberately do not animate these effects. */
typedef struct { VFScenePos pos;float angle;int target; } VFChestLid;
typedef struct { VFScenePos pos;int block;double start;float phase; } VFLeafFx;
static VFChestLid scene_lids[VF_SCENE_PROPS];
static VFLeafFx scene_leaves[220];
static int scene_lid_count,scene_leaf_count,scene_bound,scene_dimension;
static uint64_t scene_epoch,scene_seen;
static double scene_last;
static int scene_equal(VFScenePos a,VFScenePos b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static void scene_reset(void){
 scene_lid_count=scene_leaf_count=scene_bound=0;scene_last=0;scene_seen=scene_epoch=0;
}
static void scene_update(double now){
 if(!scene_bound||scene_epoch!=state.scene_epoch||scene_dimension!=state.dimension||state.scene_seq<scene_seen){
  scene_reset();scene_bound=1;scene_epoch=state.scene_epoch;scene_dimension=state.dimension;scene_seen=state.scene_seq;
 }
 double dt=scene_last?fmin(.1,fmax(0,now-scene_last)):0;scene_last=now;
 for(int i=0;i<scene_lid_count;i++)scene_lids[i].target=0;
 for(int i=0;i<state.open_chest_count&&i<VF_SCENE_PROPS;i++){
  VFScenePos p=state.open_chests[i];int at=-1;
  for(int j=0;j<scene_lid_count;j++)if(scene_equal(scene_lids[j].pos,p)){at=j;break;}
  if(at<0&&scene_lid_count<VF_SCENE_PROPS){at=scene_lid_count++;scene_lids[at]=(VFChestLid){p,0,1};}
  if(at>=0)scene_lids[at].target=1;
 }
 float weight=(float)(1-exp(-dt*12));
 for(int i=scene_lid_count-1;i>=0;i--){
  VFChestLid *l=scene_lids+i;l->angle+=(l->target-l->angle)*weight;
  if(!l->target&&l->angle<.001f)*l=scene_lids[--scene_lid_count];
 }
 for(int i=0;i<state.scene_event_count&&i<VF_SCENE_EVENTS;i++){
  VFSceneEvent e=state.scene_events[i];if(e.seq<=scene_seen)continue;
  if(scene_leaf_count==220){memmove(scene_leaves,scene_leaves+1,219*sizeof(*scene_leaves));scene_leaf_count--;}
  float phase=(hash3(e.pos.x,e.pos.y,e.pos.z)&65535)*(.000095875262f);
  scene_leaves[scene_leaf_count++]=(VFLeafFx){e.pos,e.block,now,phase};scene_seen=e.seq;
 }
}
static float scene_chest_angle(int x,int y,int z){
 VFScenePos pos={x,y,z};
 for(int i=0;i<scene_lid_count;i++)if(scene_equal(scene_lids[i].pos,pos))return scene_lids[i].angle*1.35f;
 return 0;
}
static int scene_chest_ray(V local,V dir,int x,int y,int z,int material,int lid_only,float enter,float leave,Hit *out){
 typedef struct {V lo,hi;int hinge,metal;} Piece;
 const Piece p[]={
  {{.065f,.07f,.065f},{.935f,.56f,.935f},0,0},
  {{.10f,.015f,.10f},{.24f,.095f,.24f},0,0},
  {{.76f,.015f,.10f},{.90f,.095f,.24f},0,0},
  {{.10f,.015f,.76f},{.24f,.095f,.90f},0,0},
  {{.76f,.015f,.76f},{.90f,.095f,.90f},0,0},
  {{.045f,.57f,.045f},{.955f,.83f,.955f},1,0},
  {{.44f,.50f,.020f},{.56f,.69f,.075f},1,1}
 };
 float angle=scene_chest_angle(x,y,z),co=cosf(angle),si=sinf(angle);
 V transformed={local.x,.57f+(local.y-.57f)*co+(local.z-.92f)*si,.92f-(local.y-.57f)*si+(local.z-.92f)*co};
 V direction={dir.x,dir.y*co+dir.z*si,-dir.y*si+dir.z*co};
 float best=leave+.0003f;int found=0;
 for(size_t i=lid_only?5:0;i<sizeof(p)/sizeof(*p);i++){
  float t;int a=0;
  if(ray_box(p[i].hinge?transformed:local,p[i].hinge?direction:dir,p[i].lo,p[i].hi,&t,&a)&&t>=enter-.0003f&&t<best){
   best=t;*out=(Hit){t,p[i].metal?130:material,x,y,z,a};found=1;
  }
 }
 return found;
}
static void scene_draw_leaves(V eye,V f,V r,V u,float focal,double now){
 for(int i=scene_leaf_count-1;i>=0;i--){
  const VFLeafFx e=scene_leaves[i];float age=(float)fmax(0,now-e.start),size=.14f*(1-age/2.5f);
  V p={e.pos.x+.5f+.32f*sinf(age*4+e.phase),e.pos.y+.5f-age*(1.6f+.2f*e.phase),e.pos.z+.5f+.25f*cosf(age*3+e.phase)};
  if(size<=0||voxel((int)floorf(p.x),(int)floorf(p.y),(int)floorf(p.z))){scene_leaves[i]=scene_leaves[--scene_leaf_count];continue;}
  V d={p.x-eye.x,p.y-eye.y,p.z-eye.z};float z=dot(d,f);if(z<.15f||z>64)continue;
  float s=focal/z;int x=(int)(SW*.5f+s*dot(d,r)),y=(int)(SH*.5f-s*dot(d,u));
  int w=SDL_min(12,SDL_max(1,(int)(s*size))),h=SDL_max(1,w/3);
  uint32_t color=e.block==25?0xff8cb8:e.block==18?0x2e6f54:0x6bb030;
  for(int j=0;j<h;j++)for(int k=0;k<w;k++){
   int xx=x+k-w/2,yy=y+j-h/2;
   if((unsigned)xx>=SW||(unsigned)yy>=SH)continue;
   int at=yy*SW+xx;if(z<depth[at]){frame[at]=lerp_color(frame[at],color,.85f);depth[at]=z;}
  }
 }
}

/* Web's two-box drifting voxel clouds. Only candidate 32-block cells that
 * intersect the ray's narrow altitude band are considered; no chunk edits. */
static int scene_cloud_ray(V eye,V dir,float drift,float limit,float *hit,uint32_t *color){
 float a=0,b=limit;
 if(fabsf(dir.y)<1e-6f){if(eye.y<58||eye.y>63)return 0;}
 else{
  float lo=(58-eye.y)/dir.y,hi=(63-eye.y)/dir.y;
  a=fmaxf(0,fminf(lo,hi));b=fminf(limit,fmaxf(lo,hi));if(a>b||b<=0)return 0;
 }
 float ax=eye.x+dir.x*a-drift,bx=eye.x+dir.x*b-drift,az=eye.z+dir.z*a,bz=eye.z+dir.z*b;
 int center_x=(int)floorf((eye.x-drift)/32),center_z=(int)floorf(eye.z/32);
 int x0=SDL_max(center_x-2,(int)floorf(fminf(ax,bx)/32)),x1=SDL_min(center_x+2,(int)floorf(fmaxf(ax,bx)/32));
 int z0=SDL_max(center_z-2,(int)floorf(fminf(az,bz)/32)),z1=SDL_min(center_z+2,(int)floorf(fmaxf(az,bz)/32));
 int found=0;float best=limit;uint32_t c=0;
 for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
  uint32_t h=((uint32_t)(x+91)*374761393u)^((uint32_t)(z+37)*668265263u);
  if(h%5==0)continue;
  V p={x*32.f+(h%13)+drift,58.f+(h%4),z*32.f+((h>>5)%15)};
  V lo[2]={p,{p.x+3,p.y+1,p.z+1}},hi[2]={{p.x+10,p.y+1,p.z+5},{p.x+8,p.y+2,p.z+4}};
  for(int j=0;j<2;j++){float t=0;int axis=0;if(ray_box(eye,dir,lo[j],hi[j],&t,&axis)&&t>0&&t<best){best=t;found=1;c=j?0xedf2e8:0xdee8e3;if(axis!=1)c=lerp_color(0x9fa9ad,c,.72f);}}
 }
 if(found){*hit=best;*color=c;}
 return found;
}
