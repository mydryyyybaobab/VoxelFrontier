/* Draw actual combat cues from the last simulation/snapshot. Effects share the
 * terrain depth buffer rather than revealing entities through walls. */
typedef struct {V o,f,r,u;float focal;int iso;} VFCombatCam;
static void combat_point(const VFCombatCam *c,V p,uint32_t rgb,int broad){
 float sx,sy,z=0;
 if(c->iso){
  if(p.y<iso_camera.lo||p.y>iso_camera.cap+1)return;
  VFISOPoint q=iso_project(&iso_camera,p);sx=q.x;sy=q.y;
 }else{
  V q={p.x-c->o.x,p.y-c->o.y,p.z-c->o.z};z=dot(q,c->f);
  if(z<.09f||z>38)return;
  sx=SW*.5f+c->focal*dot(q,c->r)/z;sy=SH*.5f-c->focal*dot(q,c->u)/z;
 }
 if(sx< -2||sx>SW+2||sy< -2||sy>SH+2)return;
 int x=(int)floorf(sx),y=(int)floorf(sy);
 for(int j=-broad;j<=broad;j++)for(int i=-broad;i<=broad;i++){
  int a=x+i,b=y+j;if(a<0||a>=SW||b<0||b>=SH)continue;
  int k=b*SW+a;
  if(!c->iso){if(depth[k]+.055f<z)continue;}
  else{
   unsigned owner=iso_pixel[k];
   if(owner&&owner<(unsigned)iso_count){
    V q=iso_pick[owner].p;
    if(q.x-q.z>p.x-p.z+1.0f)continue;
   }
  }
  frame[k]=lerp_color(frame[k],rgb,(i||j)?.55f:.94f);
 }
}
static void combat_segment(const VFCombatCam *c,V a,V b,uint32_t rgb,int broad){
 float d=hypotf(hypotf(b.x-a.x,b.y-a.y),b.z-a.z);
 int n=SDL_min(90,SDL_max(1,(int)ceilf(d*50)));
 for(int j=0;j<=n;j++){
  float t=(float)j/n;
  combat_point(c,(V){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t},rgb,broad);
 }
}
static int combat_wall(V a){
 int b=voxel((int)floorf(a.x),(int)floorf(a.y),(int)floorf(a.z));
 return b>0&&b!=45&&b!=55&&!water(b)&&b!=59&&b!=67;
}
static void combat_render(const VFCombatCam *c,int shots){
 for(int i=0;i<state.actor_count;i++){
  const VFActor *a=&state.actors[i];V p={a->x,a->y,a->z};
  if(fabs(p.x-state.x)>36||fabs(p.z-state.z)>36)continue;
  if(shots&&(a->type==17||a->type==18)){
   int ember=a->type==17;float d=ember?.46f:.39f,h=cosf(a->pitch);
   V tail={p.x-sinf(a->yaw)*h*d,p.y-sinf(a->pitch)*d,p.z-cosf(a->yaw)*h*d};
   combat_segment(c,tail,p,ember?0xffa14d:0xd1dcbf,ember);
  }
  if(a->cue==VF_CUE_SLASH||a->cue==VF_CUE_SLAM){
   float radius=a->cue==VF_CUE_SLAM?1.75f:.95f;float yy=p.y+.065f;
   for(int j=0;j<12;j++){
    float t=j*.5235987756f,u=(j+.6f)*.5235987756f;
    combat_segment(c,(V){p.x+sinf(t)*radius,yy,p.z+cosf(t)*radius},
      (V){p.x+sinf(u)*radius,yy,p.z+cosf(u)*radius},0xeb5c40,0);
   }
  }else if(a->has_target&&(a->cue==VF_CUE_ARROW||a->cue==VF_CUE_EMBER)){
   int arrow=a->cue==VF_CUE_ARROW;
   if(hypotf(a->target_x-p.x,a->target_z-p.z)>20||fabsf(a->target_y-p.y)>10)continue;
   p.y+=arrow?1.36f:.53f;V delta={a->target_x-p.x,a->target_y-p.y,a->target_z-p.z};
   for(int j=0;j<5;j++){
    float t=(j+.28f)*.11f,u=t+.045f;
    V lo={p.x+delta.x*t,p.y+delta.y*t,p.z+delta.z*t},hi={p.x+delta.x*u,p.y+delta.y*u,p.z+delta.z*u};
    if(combat_wall(hi))break;
    combat_segment(c,lo,hi,arrow?0x5cbdd0:0xf27d40,0);
   }
  }
 }
}
