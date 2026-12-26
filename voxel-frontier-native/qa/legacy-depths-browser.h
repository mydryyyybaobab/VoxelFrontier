/* QA port of Go's Expanse and legacy Depths chunk bytes. Native pre-parity
 * saves used an incompatible homemade realm: don't redirect them here. */
#ifndef VF_LEGACY_DEPTHS_BROWSER_H
#define VF_LEGACY_DEPTHS_BROWSER_H
#include "legacy-caves-browser.h"

enum {
 LD_MIN_X=4096,LD_MAX_X=4864,LD_OLD_X=4224,LD_Z=384,LD_OLD_Z=64,LD_PIVOT=4148,
 LD_AIR=0,LD_STONE=56,LD_BRICK=57,LD_GLOW=58,LD_MELT=59,LD_CINDER=62,LD_BARK=63,LD_LOCK=64
};
typedef struct {uint32_t seed; int legacy;} LDWorld;
typedef struct {int dx,dz,turn;} LDFort;
typedef struct {int floor,roof,molten;} LDGround;
typedef struct {int16_t x1,y1,z1,x2,y2,z2;uint8_t block;} LDRect;
#include "legacy-depths-geometry.h"

static inline int ld_contains(LDWorld w,int x,int z){
 int limit=w.legacy?LD_OLD_Z:LD_Z;
 return x>=LD_MIN_X&&x<(w.legacy?LD_OLD_X:LD_MAX_X)&&z>=-limit&&z<limit;
}
static inline int ld_valid_chunk(LDWorld w,int cx,int cz){
 return cx>=LD_MIN_X/16&&cx<(w.legacy?LD_OLD_X:LD_MAX_X)/16&&cz>=-(w.legacy?LD_OLD_Z:LD_Z)/16&&cz<(w.legacy?LD_OLD_Z:LD_Z)/16;
}
static inline int ld_locked(LDWorld w,int x,int y,int z){
 int mz=w.legacy?LD_OLD_Z:LD_Z,mx=w.legacy?LD_OLD_X:LD_MAX_X;
 return ld_contains(w,x,z)&&(y<=2||y>=61||x<LD_MIN_X+2||x>=mx-2||z< -mz+2||z>=mz-2);
}
static inline LDFort ld_fort(LDWorld w){
 if(w.legacy)return (LDFort){0};
 uint32_t r=btr_hash(733,568,-821,w.seed+983u);
 static const int row[]={-216,-108,0,108,216};
 return (LDFort){4420+(int)(r%220)-LD_PIVOT,row[(r>>8)%5]+(int)((r>>17)%51)-25,(int)(r>>30)};
}
static inline BTPos ld_at(LDFort f,BTPos p){
 BTPos q=lc_rotate(p.x-LD_PIVOT,p.z,f.turn);q.x+=LD_PIVOT+f.dx;q.z+=f.dz;q.y=p.y;return q;
}
static inline BTPos ld_local(LDFort f,BTPos p){
 BTPos q=lc_rotate(p.x-LD_PIVOT-f.dx,p.z-f.dz,(4-f.turn)%4);q.x+=LD_PIVOT;q.y=p.y;return q;
}
static inline int ld_rectdist(int x,int z,int x1,int z1,int x2,int z2){
 return lc_max(0,lc_max(lc_max(x1-x,x-x2),lc_max(z1-z,z-z2)));
}
static inline double ld_smooth(double a,double b,double v){
 double t=(v-a)/(b-a);return btr_fade(t>1?1:t<0?0:t);
}
static inline LDGround ld_ground(LDWorld w,int x,int z,LDFort f){
 double a=x-LD_MIN_X,b=z;
 int roof=55+(int)(5*btr_noise(a/18+41,b/21-51,w.seed+761u));
 if(w.legacy){
  int ground=21+(int)(5*btr_noise(a/24,b/20,w.seed+413u)+2*btr_noise(a/8,b/9,w.seed+401u));
  int bank=4138+(int)(6*btr_noise(b/25,7,w.seed+469u));
  int melt=abs(x-bank)<=12;
  if(melt)ground=13+(int)(2*btr_noise(a/8,b/8,w.seed+403u));
  return (LDGround){ground,roof,melt};
 }
 double h=23.+4.4*btr_noise(a/47,b/44,w.seed+413u)+1.4*btr_noise(a/23,b/19,w.seed+401u);
 int shiftz=(int)(13*btr_noise(a/81,51,w.seed+411u)+7*btr_noise(a/36,36,w.seed+412u));
 if(x<=4176)shiftz=0;
 else if(x<4216)shiftz=shiftz*(x-4176)/40;
 int shiftx=(int)(16*btr_noise(b/97,16,w.seed+711u)+5*btr_noise(b/46,77,w.seed+712u));
 static const int row[]={-324,-216,-108,0,108,216,324},col[]={4160,4296,4432,4568,4704,4816};
 int dry=999;
 for(int i=0;i<7;i++)dry=lc_min(dry,abs(z-row[i]-shiftz));
 for(int i=0;i<6;i++)dry=lc_min(dry,abs(x-col[i]-shiftx));
 BTPos p=ld_local(f,(BTPos){x,0,z});
 int fort=ld_rectdist(p.x,p.z,4144,-15,4209,15),shrine=ld_rectdist(x,z,4104,-8,4124,8);
 dry=lc_min(dry,lc_min(lc_max(0,fort-36),lc_max(0,shrine-26)));
 double heat=.72*btr_noise(a/66+13,b/61,w.seed+413u)+.28*btr_noise(a/23,b/27-19,w.seed+417u);
 h-=12*ld_smooth(.19,.62,heat)*ld_smooth(5,17,dry);
 int pad=lc_min(shrine,fort);
 if(pad<34)h=btr_mix(29,h,(double)pad/34);
 int ground=(int)floor(h+.5);
 return (LDGround){ground,roof,ground<17&&heat>.33&&dry>9};
}
static inline int ld_decor_clear(LDWorld w,int x,int z,LDFort f){
 if(w.legacy)return abs(z)<=17&&x>=4103&&x<=4210;
 BTPos p=ld_local(f,(BTPos){x,0,z});
 return ld_rectdist(x,z,4104,-8,4124,8)<4||ld_rectdist(p.x,p.z,4144,-15,4209,15)<4;
}
static inline void ld_put(LDWorld w,int cx,int cz,uint8_t *block,int x,int y,int z,uint8_t id){
 int lx=x-cx*16,lz=z-cz*16;
 if((unsigned)lx<16&&(unsigned)lz<16&&y>=1&&y<64&&!ld_locked(w,x,y,z))
  block[btr_index(lx,y,lz)]=id;
}
static inline int ld_base(LDWorld w,int cx,int cz,uint8_t *block){
 if(!ld_valid_chunk(w,cx,cz))return 0;
 LDFort f=ld_fort(w);
 for(int lz=0;lz<16;lz++)for(int lx=0;lx<16;lx++){
  int x=cx*16+lx,z=cz*16+lz;LDGround g=ld_ground(w,x,z,f);
  for(int y=0;y<64;y++){
   uint8_t b=LD_AIR;
   if(ld_locked(w,x,y,z))b=LD_LOCK;
   else if(y>=g.roof||y<=g.floor){
    b=LD_STONE;
    if(y==g.floor&&!g.molten&&btr_hash(x,y,z,w.seed+421u)%36==0)b=LD_GLOW;
    if(y<=g.floor&&y>5&&btr_hash(x,y,z,w.seed+491u)%79==0)b=10;
   }else if(g.molten&&y<=17)b=LD_MELT;
   block[btr_index(lx,y,lz)]=b;
  }
 }
 for(int z=cz*16-3;z<(cz+1)*16+3;z++)for(int x=cx*16-3;x<(cx+1)*16+3;x++){
  if(!ld_contains(w,x,z)||x%4||z%4||ld_decor_clear(w,x,z,f))continue;
  uint32_t r=btr_hash(x,94,z,w.seed+422u);
  if(r%7!=0)continue;
  LDGround g=ld_ground(w,x,z,f);
  if(!g.molten&&(r>>8&1)){
   /* In Go shifts and % have equal precedence: (r >> 16) % 3. */
   int top=lc_min(g.floor+7,g.floor+4+(int)((r>>16)%3));
   for(int y=g.floor+1;y<=top;y++)ld_put(w,cx,cz,block,x,y,z,LD_BARK);
   for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++)
    if(abs(i)+abs(j)<=3&&(i||j))ld_put(w,cx,cz,block,x+i,top,z+j,LD_CINDER);
   ld_put(w,cx,cz,block,x,top+1,z,LD_GLOW);
  }else{
   for(int y=g.roof-4;y<g.roof;y++)ld_put(w,cx,cz,block,x,y,z,LD_STONE);
   ld_put(w,cx,cz,block,x,g.roof-5,z,LD_GLOW);
  }
 }
 return 1;
}
static inline void ld_fill(LDWorld w,int cx,int cz,uint8_t *block,LDRect r){
 for(int z=lc_max(r.z1,cz*16);z<=lc_min(r.z2,cz*16+15);z++)
 for(int x=lc_max(r.x1,cx*16);x<=lc_min(r.x2,cx*16+15);x++)
 for(int y=r.y1;y<=r.y2;y++)ld_put(w,cx,cz,block,x,y,z,r.block);
}
static inline void ld_ops(LDWorld w,int cx,int cz,uint8_t *block,const LDRect *ops,size_t n,LDFort f,int transform){
 for(size_t i=0;i<n;i++){
  LDRect r=ops[i];
  if(transform){
   BTPos a=ld_at(f,(BTPos){r.x1,r.y1,r.z1}),b=ld_at(f,(BTPos){r.x2,r.y2,r.z2});
   r.x1=(int16_t)lc_min(a.x,b.x);r.x2=(int16_t)lc_max(a.x,b.x);
   r.z1=(int16_t)lc_min(a.z,b.z);r.z2=(int16_t)lc_max(a.z,b.z);
  }
  ld_fill(w,cx,cz,block,r);
 }
}
static inline void ld_structures(LDWorld w,int cx,int cz,uint8_t *block){
 LDFort f=ld_fort(w);
 ld_ops(w,cx,cz,block,ld_shrine_ops,sizeof(ld_shrine_ops)/sizeof(*ld_shrine_ops),f,0);
 if(w.legacy)ld_ops(w,cx,cz,block,ld_bridge_ops,sizeof(ld_bridge_ops)/sizeof(*ld_bridge_ops),f,0);
 ld_ops(w,cx,cz,block,ld_fort_ops,sizeof(ld_fort_ops)/sizeof(*ld_fort_ops),f,!w.legacy);
 if(!w.legacy){
  static const BTPos clues[]={{4116,0,-13},{4140,0,42},{4216,0,35},{4191,0,-42}};
  for(int i=0;i<4;i++){
   BTPos p=ld_at(f,clues[i]);int x=p.x,z=p.z,y=ld_ground(w,x,z,f).floor;
   ld_fill(w,cx,cz,block,(LDRect){x-1,y,z-1,x+1,y,z+1,LD_BRICK});
   ld_fill(w,cx,cz,block,(LDRect){x,y+1,z,x,y+3,z,LD_BRICK});
   ld_put(w,cx,cz,block,x,y+4,z,LD_GLOW);
   ld_put(w,cx,cz,block,x+1,y+1,z,LD_BRICK);
  }
 }
}
/* Mirrors Go's generator before stored edits. Caller loads frozen chunks and
 * overlays only legal edits after this; no bytes are written for invalid chunks. */
static inline int ld_chunk(LDWorld w,int cx,int cz,uint8_t *block){
 if(!ld_base(w,cx,cz,block))return 0;
 ld_structures(w,cx,cz,block);return 1;
}
#endif
