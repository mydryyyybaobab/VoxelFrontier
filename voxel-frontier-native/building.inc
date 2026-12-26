/* Native shape geometry uses the same block IDs as the Go wire protocol. */
enum { DOOR_X=46,DOOR_Z=47,DOOR_OPEN_X=48,DOOR_OPEN_Z=49,BLOCK_SHAPE=80 };
typedef struct {double ax,ay,az,bx,by,bz;} Box;
static const char *const material_id[]={"stone","planks","spruce_planks","birch_planks","acacia_planks","cherry_planks"};
static const char *const slab_id[]={"stone_slab","oak_slab","spruce_slab","birch_slab","acacia_slab","cherry_slab"};
static const char *const stairs_id[]={"stone_stairs","oak_stairs","spruce_stairs","birch_stairs","acacia_stairs","cherry_stairs"};
static int is_door(int b){return b>=DOOR_X&&b<=53;}
static int is_shape(int b){return b>=BLOCK_SHAPE&&b<128&&(b-BLOCK_SHAPE)%8<7;}
static int material_number(int b){return (b-BLOCK_SHAPE)/8;}
static int shape_state(int b){return (b-BLOCK_SHAPE)%8;}
static int shape_code(int m,int s){return BLOCK_SHAPE+m*8+s;}
static int geometry(int b,Box out[2]){
 Box all={0,0,0,1,1,1};out[0]=all;
 if(is_door(b)){
  int s=(b-DOOR_X)%4;
  if(s==0||s==3){out[0].az=.04;out[0].bz=.16;}else{out[0].ax=.04;out[0].bx=.16;}
  return 1;
 }
 if(is_shape(b)){
  int s=shape_state(b);
  if(s==2)return 1;
  if(s==1){out[0].ay=.5;return 1;}
  out[0].by=.5;
  if(s==0)return 1;
  out[1]=all;out[1].ay=.5;
  if(s==3)out[1].ax=.5;
  if(s==4)out[1].bx=.5;
  if(s==5)out[1].az=.5;
  if(s==6)out[1].bz=.5;
  return 2;
 }
 return 1;
}
static int shape_overlap(int b,int i,int j,int k,double x,double y,double z,double ht){
 Box q[2];int n=geometry(b,q);
 for(int a=0;a<n;a++)if(x+.27>i+q[a].ax+1e-7&&x-.27<i+q[a].bx-1e-7&&
  y+ht>j+q[a].ay+1e-7&&y<j+q[a].by-1e-7&&z+.27>k+q[a].az+1e-7&&z-.27<k+q[a].bz-1e-7)return 1;
 return 0;
}
static int point_inside(int b,double x,double y,double z){
 Box q[2];int n=geometry(b,q);for(int i=0;i<n;i++)if(x>=q[i].ax&&x<=q[i].bx&&y>=q[i].ay&&y<=q[i].by&&z>=q[i].az&&z<=q[i].bz)return 1;
 return 0;
}
static int build_item(const char *id){
 if(!strcmp(id,"door"))return DOOR_X;
 for(int i=0;i<6;i++){if(!strcmp(id,slab_id[i]))return shape_code(i,0);if(!strcmp(id,stairs_id[i]))return shape_code(i,3);}
 return 0;
}
static const char *build_drop(int b){
 if(is_door(b))return "door";
 if(!is_shape(b))return NULL;
 return shape_state(b)<3?slab_id[material_number(b)]:stairs_id[material_number(b)];
}
static int face_stairs(double yaw){
 double x=sin(yaw),z=cos(yaw);return fabs(x)>fabs(z)?x>=0?3:4:z>=0?5:6;
}
