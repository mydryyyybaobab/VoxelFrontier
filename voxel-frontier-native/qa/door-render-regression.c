#define main native_application_main
#include "../client.c"
#undef main
#include <assert.h>
static void set_voxel(int x,int y,int z,int id){
 map[((size_t)y*SPAN+z-minz)*SPAN+x-minx]=(uint8_t)id;
}
int main(void){
 minx=minz=-32;view_far=32;state=(VFState){.x=.5,.y=35.01,.z=.5,.eye=1.62,.time=90};
 memset(ready_chunks,1,sizeof ready_chunks);
 for(int id=46;id<=53;id++){
  memset(map,0,sizeof map);
  int x=1,y=35,z=2;set_voxel(x,y,z,id);
  iso_world(0);assert(iso_count>=2&&iso_count<=3);
  V lo,hi;iso_door_box(id,x,y,z,&lo,&hi);
  float width=hi.x-lo.x,length=hi.z-lo.z;
  int along=(id-46)%4==0||(id-46)%4==3;
  assert(fabsf(width-(along?1:.12f))<1e-5f&&fabsf(length-(along?.12f:1))<1e-5f);
  for(int i=1;i<=iso_count;i++)for(int j=0;j<4;j++){
   VFISOPick f=iso_pick[i];V p=f.p;
   if(j&1)p=iso_add(p,f.u);
   if(j&2)p=iso_add(p,f.v);
   assert(p.x>=lo.x-.00001f&&p.x<=hi.x+.00001f&&p.z>=lo.z-.00001f&&p.z<=hi.z+.00001f&&p.y>=lo.y&&p.y<=hi.y);
  }
  V at={x+.5f,y+.5f,z-2.f},dir={0,0,1};Hit glass[3];int layers;
  Hit h=ray(at,dir,glass,&layers);
  EyeHit e=eye_trace((EyeWorld){eye_world_read,NULL},(EyeVec){at.x,at.y,at.z},(EyeVec){dir.x,dir.y,dir.z},8);
  assert((h.block==id)==along&&(e.id==id)==along);
  at=(V){x-2.f,y+.5f,z+.5f};dir=(V){1,0,0};
  h=ray(at,dir,glass,&layers);
  e=eye_trace((EyeWorld){eye_world_read,NULL},(EyeVec){at.x,at.y,at.z},(EyeVec){dir.x,dir.y,dir.z},8);
  assert((h.block==id)==!along&&(e.id==id)==!along);
 }
 puts("All eight door states: thin isometric facets + native 3D and 2D ray visibility in both axes.");
}
