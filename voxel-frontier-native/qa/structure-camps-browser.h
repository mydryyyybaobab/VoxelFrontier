/* Go frontier_structures.go camp overlay. Terrain and climate come from the
 * browser-authoritative base port; callbacks supply world-dependent vetoes. */
#ifndef STRUCTURE_CAMPS_BROWSER_H
#define STRUCTURE_CAMPS_BROWSER_H
#include "terrain-base-browser.h"

enum {
 SC_CELL = 104, SC_LIMIT = 2048, SC_SEA = 20, SC_HEIGHT = 64, SC_CS = 16,
 SC_AIR = 0, SC_GRASS = 1, SC_DIRT = 2, SC_STONE = 3, SC_LOG = 4,
 SC_SAND = 6, SC_PLANKS = 7, SC_COBBLE = 8, SC_FURNACE = 14,
 SC_WORKBENCH = 15, SC_WATER = 16, SC_SNOW = 17, SC_CHEST = 31, SC_TORCH = 45, SC_CANVAS = 54
};

typedef struct { int x, y, z, variant; } SCCamp;
typedef int (*SCVeto)(void *, int, int);
/* frozen14: any existing frozen chunk intersecting the inclusive world-block
 * span (x±14,z±14). village49: any villagesAround(x,z) whose coordinate
 * differences are BOTH strictly below 49 (including legacy villages). */
typedef struct {
 uint32_t seed;
 int gen;
 void *ctx;
 SCVeto frozen14, village49;
} SCCampWorld;

static inline int sc_abs(int v){ return v < 0 ? -v : v; }
static inline int sc_camp_at(SCCampWorld w, int cx, int cz, SCCamp *out){
 if(w.gen < 7 || !w.frozen14 || !w.village49) return 0;
 uint32_t h = btr_hash(cx, 267, cz, w.seed + 604u);
 if(h % 100 >= (w.gen==BTR_BALANCED_GEN?34u:45u)) return 0;
 int margin=w.gen==BTR_BALANCED_GEN?40:25,jitter=w.gen==BTR_BALANCED_GEN?24:54;
 int x = cx * SC_CELL + margin + (int)((h >> 8) % (unsigned)jitter);
 int z = cz * SC_CELL + margin + (int)((h >> 16) % (unsigned)jitter);
 if(x < -SC_LIMIT+14 || x >= SC_LIMIT-14 || z < -SC_LIMIT+14 || z >= SC_LIMIT-14)
  return 0;
 if(w.frozen14(w.ctx, x, z)) return 0;
 int y = btr_height(w.seed, w.gen, x, z);
 if(y < SC_SEA+2) return 0;
 static const int sides[4][2] = {{8,0},{-8,0},{0,8},{0,-8}};
 for(int i=0; i<4; i++){
  int height = btr_height(w.seed, w.gen, x+sides[i][0], z+sides[i][1]);
  if(height < SC_SEA || sc_abs(height-y) > 4) return 0;
 }
 if(w.village49(w.ctx, x, z)) return 0;
 *out = (SCCamp){x,y,z,(int)((h >> 24) % 2)};
 return 1;
}

/* Visit the same 3x3 cells in the same order as World.campsAround. */
static inline int sc_camps_around(SCCampWorld w, int x, int z, SCCamp out[9]){
 int cx=btr_div(x,SC_CELL), cz=btr_div(z,SC_CELL), n=0;
 for(int j=cz-1;j<=cz+1;j++) for(int i=cx-1;i<=cx+1;i++)
  if(sc_camp_at(w,i,j,&out[n])) n++;
 return n;
}

/* This only answers the camp portion of overworld cave protection: pass
 * caveRadius+14 for Go cave systems, or length+17 for woven anchors. */
static inline int sc_camp_within(SCCampWorld w, int x, int z, int radius){
 SCCamp cs[9]; int n = sc_camps_around(w,x,z,cs);
 for(int i=0; i<n; i++)
  if(sc_abs(cs[i].x-x)<=radius && sc_abs(cs[i].z-z)<=radius) return 1;
 return 0;
}

static inline BTPos sc_camp_chest(SCCamp c){ return (BTPos){c.x-5,c.y+1,c.z-1}; }

static inline void sc_put(uint8_t *blocks, int x0, int z0, SCCamp c,
                          int x, int y, int z, unsigned id){
 x += c.x-x0; z += c.z-z0; y += c.y;
 if((unsigned)x < SC_CS && (unsigned)z < SC_CS && y >= 1 && y < SC_HEIGHT)
  blocks[btr_index(x,y,z)] = (uint8_t)id;
}

static inline void sc_grade(uint8_t *blocks,SCCampWorld w,SCCamp c,int x0,int z0){
 for(int lz=0;lz<SC_CS;lz++) for(int lx=0;lx<SC_CS;lx++){
  int x=x0+lx,z=z0+lz,dx=x-c.x,dz=z-c.z;
  if(dx*dx+dz*dz>110) continue;
  int natural=btr_height(w.seed,w.gen,x,z),h=c.y;
  double radius=hypot(dx,dz);
  if(radius>8) h=(int)round(c.y+(natural-c.y)*(radius-8)/3);
  int climate=btr_climate(w.seed,w.gen,x,z);
  int surface=climate==BTR_DESERT?SC_SAND:climate==BTR_SNOW?SC_SNOW:SC_GRASS;
  int y=(natural<h?natural:h)-2;
  for(y=y<1?1:y; y<SC_HEIGHT;y++){
   int b=y<h-2?SC_STONE:y<h?SC_DIRT:y==h?surface:SC_AIR;
   blocks[btr_index(lx,y,lz)]=(uint8_t)b;
  }
 }
}

static inline void sc_build_camps(SCCampWorld w,int cx,int cz,uint8_t *blocks){
 if(w.gen<7) return;
 int x0=cx*SC_CS,z0=cz*SC_CS;
 SCCamp cs[9]; int n=sc_camps_around(w,x0+8,z0+8,cs);
 for(int i=0;i<n;i++){
  SCCamp c=cs[i];
  if(sc_abs(c.x-x0-8)>23 || sc_abs(c.z-z0-8)>23) continue;
  sc_grade(blocks,w,c,x0,z0);
  for(int sx=-5;sx<=5;sx+=10){
   for(int x=-2;x<=2;x++) for(int z=-3;z<=1;z++)
    sc_put(blocks,x0,z0,c,sx+x,0,z,SC_PLANKS);
   for(int r=0;r<=2;r++) for(int z=-3;z<=1;z++){
    if(sx>0 && c.variant==1 && r==1 && z==0) continue;
    sc_put(blocks,x0,z0,c,sx-2+r,1+r,z,SC_CANVAS);
    sc_put(blocks,x0,z0,c,sx+2-r,1+r,z,SC_CANVAS);
   }
   for(int y=1;y<=3;y++) sc_put(blocks,x0,z0,c,sx,y,-3,SC_LOG);
   sc_put(blocks,x0,z0,c,sx,1,-2,SC_PLANKS);
  }
  sc_put(blocks,x0,z0,c,-5,1,-1,SC_CHEST);
  sc_put(blocks,x0,z0,c,5,1,-1,SC_WORKBENCH);
  sc_put(blocks,x0,z0,c,1,1,4,SC_COBBLE);
  sc_put(blocks,x0,z0,c,-1,1,4,SC_COBBLE);
  sc_put(blocks,x0,z0,c,0,1,5,SC_COBBLE);
  sc_put(blocks,x0,z0,c,0,1,3,SC_COBBLE);
  sc_put(blocks,x0,z0,c,0,1,4,SC_LOG);
  sc_put(blocks,x0,z0,c,0,2,4,SC_TORCH);
  sc_put(blocks,x0,z0,c,2,1,3,SC_FURNACE);
  for(int x=-7;x<=7;x+=14){
   sc_put(blocks,x0,z0,c,x,1,3,SC_LOG);
   sc_put(blocks,x0,z0,c,x,2,3,SC_TORCH);
  }
 }
}
#endif
