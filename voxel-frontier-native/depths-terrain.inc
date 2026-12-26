#include "new-depths-runtime.inc"
/* Separate bounded address space. Surface save coordinates are never repurposed. */
enum { DEPTH_X=8192,DEPTH_LIMIT=96, D_STONE=56,D_BRICK=57,D_GLOW=58,D_MELT=59,D_GATE=60,D_ALTAR=61,D_CINDER=62,D_LOCK=64 };
enum { D_GUARDIAN=13,D_KNIGHT=14,D_SENTINEL=15 };
static int guard_bit(int kind){return kind>=D_GUARDIAN&&kind<=(world_gen==2?16:D_SENTINEL)?1<<(kind-D_GUARDIAN):0;}
static int depth_x(int x){return world_gen==2?x>=LD_MIN_X&&x<(parity_world.depths_legacy?LD_OLD_X:LD_MAX_X):x>=DEPTH_X-DEPTH_LIMIT&&x<DEPTH_X+DEPTH_LIMIT;}
static int world_coord(int x,int z){return (x>=-2048&&x<2048&&z>=-2048&&z<2048)||(world_gen==2?ld_contains(parity_depth_world(),x,z):depth_x(x)&&z>=-DEPTH_LIMIT&&z<DEPTH_LIMIT);}
static int in_depths(void){return depth_x((int)floor(p.x));}
static int depth_locked_block(int x,int y,int z,int b){
 if(world_gen==2)return ld_locked(parity_depth_world(),x,y,z)||nd_fixed(parity_depth_world(),(BTPos){x,y,z});
 return depth_x(x)&&(b==D_MELT||b==D_LOCK||b==D_ALTAR||b==D_GATE||y<=4||abs(x-DEPTH_X)>=DEPTH_LIMIT-2||abs(z)>=DEPTH_LIMIT-2);
}
static int depth_world(int xx,int y,int z){
 int x=xx-DEPTH_X,ax=abs(x);
 if(y<0)return D_STONE;
 if(y>=64)return 0;
 if(ax>=DEPTH_LIMIT-2||abs(z)>=DEPTH_LIMIT-2||y<=4)return D_STONE;
 if(z>=24&&z<=51&&ax<=10){
  if(y<19)return D_STONE;
  if(y==19)return (z%7==0&&ax<=6)?D_CINDER:D_BRICK;
  if(y>29)return AIR;
  if(y>=27)return D_BRICK;
  if(y==20&&ax==0&&z==47)return D_ALTAR;
  if(z==24&&ax<=2&&y<=23)return AIR;
  if((ax==10||z==24||z==51)&&y<=26)return (y==23&&((z+x)%7==0))?D_GLOW:D_BRICK;
  if(z==41&&ax>3&&y<25)return D_BRICK;
  if((ax==8||ax==4)&&(z==29||z==36||z==44)&&y<26)return y==23?D_GLOW:D_BRICK;
  return AIR;
 }
 if(ax<=5&&z>=-9&&z<=24){
  if(y==20&&x==0&&z==-4)return D_GATE;
  if(y==20&&ax==4&&(z==0||z==7||z==15||z==22))return D_GLOW;
  if(y==19&&((z<9||z>=24)||ax<=3))return D_BRICK;
  if(y<19&&z<9)return D_STONE;
  if(y<=15&&z>=9&&z<24)return y==15?D_MELT:D_STONE;
  return AIR;
 }
 int h=20+(int)(3.7*sin(x*.19)+2.8*cos(z*.15)+2*sin((x+z)*.18));
 if(z>=9&&z<24&&ax<24){if(y==15)return D_MELT;if(y>15)return AIR;h=14;}
 if(y>h){
  if(y<=h+2&&seeded(x,z,73)<.027)return D_CINDER;
  return AIR;
 }
 if(y>7&&y<h-1&&seeded(x+y,z-y,74)<.022)return D_GLOW;
 return y==h&&seeded(x,z,77)<.24?D_CINDER:D_STONE;
}
