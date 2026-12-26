/* Exact Go terrain and ore field, for parity QA before enabling the rest
 * of the structure/cave port. Deliberately not switching existing saves. */
#ifndef TERRAIN_BASE_BROWSER_H
#define TERRAIN_BASE_BROWSER_H
#include <math.h>
#include <stdint.h>
#include <string.h>
enum { BTR_BALANCED_GEN=15 }; /* Native-only; never a Go/import generation. */
enum { BTR_MEADOW=1,BTR_FOREST,BTR_DESERT,BTR_ACACIA,BTR_BIRCH,BTR_CHERRY,BTR_SNOW,BTR_COAST };
static inline uint32_t btr_hash(int x,int y,int z,uint32_t seed){
 uint32_t h=(uint32_t)x*0x8da6b343u^(uint32_t)y*0xd8163841u^(uint32_t)z*0xcb1ab31fu^seed;
 h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);
}
static inline int btr_survey_origin_gen(uint32_t seed,int gen,int i,int j,int *x,int *z,int *facing){
 uint32_t h=btr_hash(i,516,j,seed+139u);
 if(h%100>=(gen==BTR_BALANCED_GEN?40u:56u))return 0;
 unsigned jitter=gen==BTR_BALANCED_GEN?30u:68u;int margin=gen==BTR_BALANCED_GEN?41:22;
 int a=i*112+margin+(int)((h>>8)%jitter);
 int b=j*112+margin+(int)((h>>16)%jitter);
 if(a<-2048+12||a>=2048-12||
    b<-2048+12||b>=2048-12)return 0;
 *x=a;*z=b;*facing=(int)((h>>24)&3u);
 return 1;
}
static inline double btr_val(int x,int y,int z,uint32_t seed){return btr_hash(x,y,z,seed)/4294967295.*2.-1.;}
static inline double btr_fade(double t){return t*t*(3.-2.*t);}
static inline double btr_mix(double a,double b,double k){return a+(b-a)*k;}
static inline double btr_layer(int x,int y,int z,uint32_t s,double u,double v){
 return btr_mix(btr_mix(btr_val(x,y,z,s),btr_val(x+1,y,z,s),u),
   btr_mix(btr_val(x,y,z+1,s),btr_val(x+1,y,z+1,s),u),v);
}
static inline double btr_noise(double x,double z,uint32_t s){
 int a=(int)floor(x),b=(int)floor(z);return btr_layer(a,0,b,s,btr_fade(x-a),btr_fade(z-b));
}
static inline double btr_noise3(double x,double y,double z,uint32_t s){
 int a=(int)floor(x),b=(int)floor(y),c=(int)floor(z);
 double u=btr_fade(x-a),v=btr_fade(y-b),w=btr_fade(z-c);
 return btr_mix(btr_layer(a,b,c,s,u,w),btr_layer(a,b+1,c,s,u,w),v);
}
static inline int btr_height(uint32_t s,int gen,int x,int z){
 double a=x,b=z;
 if(gen<2){
  double u=a+7*btr_noise(a/47+11,b/47,s+3),v=b+7*btr_noise(a/47,b/47-21,s+7);
  int h=(int)round(23+9*btr_noise(u/67,v/67,s)+5*btr_noise(u/25,v/25,s+1)+1.4*btr_noise(u/9,v/9,s+2));
  return h<8?8:h>47?47:h;
 }
 if(gen==BTR_BALANCED_GEN){
  /* Broad coast gradients, gentle hills and a small seed-dependent starter
   * land shoulder. Outside 84 blocks no special spawn blending occurs. */
  double c=btr_noise(a/155+11,b/155-7,s+50)*.8+btr_noise(a/73-4,b/73+16,s+53)*.2;
  double land=btr_fade(fmin(1,fmax(0,(c+.52)/.49)));
  double hills=2.8*btr_noise(a/39+9,b/39,s+4)+1.05*btr_noise(a/15,b/15-8,s+5);
  double h=8+18.0*land+land*hills+(1-land)*2*btr_noise(a/30,b/30,s+6);
  double starter=1-btr_fade(fmin(1,fmax(0,(hypot(a,b)-30)/54)));
  double target=25+1.2*btr_noise(a/31,b/31,s+99);
  h+=starter*fmax(0,target-h);
  int result=(int)round(h);return result<5?5:result>48?48:result;
 }
 double c=btr_noise(a/155+11,b/155-7,s+50)*.8+btr_noise(a/73-4,b/73+16,s+53)*.2;
 double land=btr_fade(fmin(1,fmax(0,(c+.50)/(-.05+.50))));
 double hills=4*btr_noise(a/36+9,b/36,s+4)+1.5*btr_noise(a/13,b/13-8,s+5);
 double floor=2*btr_noise(a/28,b/28,s+6);
 int h=(int)round(8+17*land+land*hills+(1-land)*floor);
 return h<5?5:h>48?48:h;
}
static inline int btr_climate(uint32_t s,int gen,int x,int z){
 double a=x,b=z,temp=btr_noise(a/180+38,b/180-17,s+51)-.22,wet=btr_noise(a/88-27,b/88+45,s+52)+.12;
 if(gen==BTR_BALANCED_GEN){
  temp=btr_noise(a/126+38,b/126-17,s+51)-.07;
  wet=btr_noise(a/72-27,b/72+45,s+52)+.04;
  double f=1-btr_fade(fmin(1,fmax(0,(hypot(a,b)-25)/45)));
  temp=btr_mix(temp,.06,f);wet=btr_mix(wet,.18,f);
  int base=temp<-.29?BTR_SNOW:temp>.22&&wet<.12?BTR_DESERT:wet>.10?BTR_FOREST:BTR_MEADOW;
  double v=btr_noise(a/54+14,b/54-22,s+81);
  if(base==BTR_FOREST)return v<-.29?BTR_BIRCH:v>.29?BTR_CHERRY:base;
  return base==BTR_MEADOW&&v>.22?BTR_ACACIA:base;
 }
 int base=temp<-.25?BTR_SNOW:temp>.20&&wet<.10?BTR_DESERT:wet>.18?BTR_FOREST:BTR_MEADOW;
 if(gen<4)return base;
 double v=btr_noise(a/67+14,b/67-22,s+81);
 if(base==BTR_FOREST)return v<-.24?BTR_BIRCH:v>.43?BTR_CHERRY:base;
 return base==BTR_MEADOW&&v>.25?BTR_ACACIA:base;
}
static inline int btr_div(int a,int b){return a/b-(a%b<0);}
static inline int btr_index(int x,int y,int z){return (y*16+z)*16+x;}
typedef struct {int x,y,z;} BTPos;
static inline int btr_eq(BTPos a,BTPos b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
/* Native ore-cell quotas: deterministic permutations distribute common veins
 * through each 4x4 tile, one deep diamond cell per 6x5 tile. Caves and the
 * actual terrain still mask veins; resources are not granted or guaranteed. */
static inline int btr_balanced_ore(uint32_t s,int i,int k,int j,int y,uint32_t seed,int *count){
 int di=btr_div(i,6),dj=btr_div(j,5),slot=(i-di*6)+6*(j-dj*5);
 if(k==0&&slot==(int)(btr_hash(di,417,dj,s+91)%30)){*count=1+(int)(seed%3);return 12;}
 int ci=btr_div(i,4),cj=btr_div(j,4),local=(i-ci*4)+4*(j-cj*4);
 uint32_t tile=btr_hash(ci,701+k,cj,s+137);
 int rank=(local*(1+2*(int)((tile>>8)&7))+(int)(tile&15))&15;
 if(rank>=11)return 0;
 if(rank==0&&y<35&&(tile&16)){*count=2+(int)(seed%3);return 29;}
 if((rank==1||rank==2)&&y<25){*count=2+(int)(seed%3);return 11;}
 if(rank<7&&y<37){*count=3+(int)(seed%4);return 10;}
 if(rank<9){*count=3+(int)(seed%4);return 13;}
 *count=4+(int)((seed>>5)%5);return 9;
}
static inline void btr_ores(uint32_t s,int gen,int cx,int cz,uint8_t *field){
 const BTPos dirs[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
 const int x0=cx*16,z0=cz*16;
 memset(field,0,16384);
 for(int j=btr_div(z0-2,12);j<=btr_div(z0+17,12);j++)
 for(int i=btr_div(x0-2,12);i<=btr_div(x0+17,12);i++)
 for(int k=0;k<5;k++){
  uint32_t seed=btr_hash(i,k,j,s+117);
  if(gen!=BTR_BALANCED_GEN&&seed%100>=68)continue;
  BTPos m={i*12+4+(int)((seed>>8)%4),k*10+3+(int)((seed>>16)%4),j*12+4+(int)((seed>>12)%4)};
  unsigned roll=(seed>>20)%100;
  int ore=9,count=4+(int)((seed>>5)%5);
  if(gen==BTR_BALANCED_GEN){ore=btr_balanced_ore(s,i,k,j,m.y,seed,&count);if(!ore)continue;}
  else if(gen>=4&&m.y<35&&roll<5){ore=29;count=1+(int)(seed%3);}
  else if(m.y<15&&roll<9){ore=12;count=1+(int)(seed%3);}
  else if(m.y<25&&roll<22){ore=11;count=2+(int)(seed%3);}
  else if(m.y<37&&roll<65){ore=10;count=3+(int)(seed%4);}
  else if(roll<82){ore=13;count=3+(int)(seed%4);}
  BTPos nodes[8]={m};int n=1;uint32_t state=seed|1u;
  for(int a=0;n<count&&a<64;a++){
   state^=state<<13;state^=state>>17;state^=state<<5;
   BTPos p=nodes[state%(unsigned)n],d=dirs[(state>>8)%6],q={p.x+d.x,p.y+d.y,p.z+d.z};
   if(q.y<2||q.x>m.x+2||q.x<m.x-2||q.y>m.y+2||q.y<m.y-2||q.z>m.z+2||q.z<m.z-2)continue;
   int dup=0;for(int a2=0;a2<n;a2++)if(btr_eq(nodes[a2],q)){dup=1;break;}
   if(!dup)nodes[n++]=q;
  }
  for(int a=0;a<n;a++){
   BTPos q=nodes[a];int x=q.x-x0,z=q.z-z0;
   if((unsigned)x<16&&(unsigned)z<16)field[btr_index(x,q.y,z)]=(uint8_t)ore;
  }
 }
}
static inline void btr_base_chunk(uint32_t seed,int gen,int cx,int cz,uint8_t *block){
 uint8_t ore[16384];btr_ores(seed,gen,cx,cz,ore);memset(block,0,16384);
 for(int lz=0;lz<16;lz++)for(int lx=0;lx<16;lx++){
  int x=cx*16+lx,z=cz*16+lz,h=btr_height(seed,gen,x,z),bio=gen>=2?btr_climate(seed,gen,x,z):BTR_MEADOW;
  for(int y=0;y<=h;y++){
   int b=3,ix=btr_index(lx,y,lz);
   if(y&&((gen<2&&h<=15&&y>=h-3)||(gen>=2&&(h<=21||bio==BTR_DESERT)&&y>=h-4)))b=6;
   else if(y==h)b=bio==BTR_SNOW?17:1;
   else if(y&&y>=h-3)b=2;
   if(y>1&&y<h-4){
    if(btr_noise3(x/12.,y/8.,z/12.,seed+29)>.57)continue;
    if(ore[ix])b=ore[ix];
   }
   block[ix]=(uint8_t)b;
  }
  if(gen>=2){
   for(int y=h+1;y<=20;y++)block[btr_index(lx,y,lz)]=16;
   if(bio==BTR_DESERT&&h>21&&btr_hash(x,73,z,seed)%1000<3){
    block[btr_index(lx,h+1,lz)]=19;block[btr_index(lx,h+2,lz)]=19;
   }
  }
 }
}
static inline int btr_is_trunk(int b){return b==4||b==20||b==22||b==24||b==68;}
static inline int btr_is_foliage(int b){return b==5||b==18||b==21||b==23||b==25;}
/* Two guaranteed opposing seed-jittered starter tree positions, with
 * normal biome-specific tree geometry. Suppress competing trees within 4. */
static inline int btr_starter_tree(uint32_t seed,int x,int z){
 if(x< -18||x>18||z< -18||z>18)return 0;
 int turn=(int)(btr_hash(0,88,0,seed)&1),near_tree=0;
 for(int side=-1;side<=1;side+=2){
  uint32_t h=btr_hash(side,89,turn,seed);int a=side*12+(int)(h%5)-2,b=side*(turn?12:-12)+(int)((h>>8)%5)-2;
  int dx=x-a,dz=z-b;if(!dx&&!dz)return 1;if(dx*dx+dz*dz<=16)near_tree=1;
 }
 return near_tree?-1:0;
}
static inline int btr_tree(uint32_t seed,int gen,int x,int z){
 if(gen==BTR_BALANCED_GEN){int starter=btr_starter_tree(seed,x,z);if(starter)return starter>0;}
 uint32_t pri=btr_hash(x,37,z,seed);unsigned roll=pri%1000;
 if(gen>=3){
  if(roll>=45||btr_height(seed,gen,x,z)<=21)return 0;
  int bio=btr_climate(seed,gen,x,z);
  if(bio==BTR_DESERT||(bio==BTR_MEADOW&&roll>=5)||(bio==BTR_ACACIA&&roll>=12)||(bio==BTR_SNOW&&roll>=23))return 0;
  for(int dz=-4;dz<=4;dz++)for(int dx=-4;dx<=4;dx++){
   if((!dx&&!dz)||dx*dx+dz*dz>16)continue;
   uint32_t other=btr_hash(x+dx,37,z+dz,seed);
   if(other%1000<45&&(other<pri||(other==pri&&(dx<0||(!dx&&dz<0)))))return 0;
  }
  return 1;
 }
 if(roll>=70)return 0;
 int h=btr_height(seed,gen,x,z);
 if(gen<2)return roll<24&&h>=15&&h<39;
 if(h<=21)return 0;
 int bio=btr_climate(seed,gen,x,z);
 return roll<(bio==BTR_FOREST?70u:bio==BTR_SNOW?34u:bio==BTR_MEADOW?4u:0u);
}
static inline void btr_wood(uint8_t *b,int x0,int z0,int x,int y,int z,int id){
 x-=x0;z-=z0;
 if((unsigned)x>=16||(unsigned)z>=16||(unsigned)y>=64)return;
 uint8_t *q=b+btr_index(x,y,z);
 if(!*q||(btr_is_trunk(id)&&btr_is_foliage(*q)))*q=(uint8_t)id;
}
static inline void btr_trees(uint32_t seed,int gen,int spruce,int cx,int cz,uint8_t *b){
 int x0=cx*16,z0=cz*16;
 for(int z=z0-3;z<z0+19;z++)for(int x=x0-3;x<x0+19;x++){
  if(!btr_tree(seed,gen,x,z))continue;
  int h=btr_height(seed,gen,x,z),bio=btr_climate(seed,gen,x,z),trunk=4,leaf=5;
  int tall=4+(int)(btr_hash(x,42,z,seed)%2);
  if(gen>=3){
   unsigned variant=btr_hash(x,94,z,seed)%100;
   tall=5+(int)(btr_hash(x,42,z,seed)%3);
   if(bio==BTR_SNOW){
    tall=7+(int)(btr_hash(x,42,z,seed)%2);trunk=spruce?68:4;
    for(int y=h+1;y<=h+tall;y++)btr_wood(b,x0,z0,x,y,z,trunk);
    for(int dy=0;dy<=5;dy++){
     int r=(5-dy)/2+1;
     for(int dz=-r;dz<=r;dz++)for(int dx=-r;dx<=r;dx++)
      if(dx*dx+dz*dz<=r*r)btr_wood(b,x0,z0,x+dx,h+tall-3+dy,z+dz,18);
    }
    continue;
   }
   if((gen>=4&&bio==BTR_BIRCH)||(gen==3&&variant<34)){trunk=20;leaf=21;tall++;}
   else if((gen>=4&&bio==BTR_CHERRY)||(gen==3&&variant<50)){trunk=24;leaf=25;tall=5;}
   else if((gen>=4&&bio==BTR_ACACIA)||(gen==3&&variant<68)){trunk=22;leaf=23;tall=5;}
   for(int y=h+1;y<=h+tall;y++)btr_wood(b,x0,z0,x,y,z,trunk);
   for(int dy=-1;dy<=2;dy++)for(int dz=-3;dz<=3;dz++)for(int dx=-3;dx<=3;dx++){
    if(trunk==22&&(dy==2||dy==-1))continue;
    int radius=trunk==22?9:dy==2?2:5;
    if(dx*dx+dz*dz<=radius)btr_wood(b,x0,z0,x+dx,h+tall+dy,z+dz,leaf);
   }
   continue;
  }
  for(int y=h+1;y<=h+tall;y++)btr_wood(b,x0,z0,x,y,z,4);
  if(gen>=2&&bio==BTR_SNOW){
   for(int dy=0;dy<=4;dy++){
    int r=(4-dy)/2+1;
    for(int dz=-r;dz<=r;dz++)for(int dx=-r;dx<=r;dx++)
     if(dx*dx+dz*dz<=r*r)btr_wood(b,x0,z0,x+dx,h+tall-2+dy,z+dz,18);
   }
  }else for(int dy=-1;dy<=2;dy++)for(int dz=-2;dz<=2;dz++)for(int dx=-2;dx<=2;dx++){
   int q=dx*dx+dz*dz;if(q<=5&&!(dy==2&&q>2))btr_wood(b,x0,z0,x+dx,h+tall+dy,z+dz,5);
  }
 }
}
#endif
