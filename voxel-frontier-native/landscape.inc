/* Seeded terrain v1 for standalone Native worlds. All queries are order-independent. */
enum { BIO_LEGACY,BIO_MEADOW,BIO_FOREST,BIO_DESERT,BIO_ACACIA,BIO_BIRCH,BIO_CHERRY,BIO_SNOW,BIO_COAST };
enum { GEOVILLAGE=1,GEOOBS=2, GEOSIZE=96,CAVEGRID=64 };
enum { EXP_SETTLEMENT=1,EXP_CAVE=2,EXP_OBSERVATORY=4,EXP_CACHE=8 };
typedef struct {int x,z,y,kind,biome,valid;} Place;
static Place parity_site_at(int x,int z);
static Place parity_nearest_site(int x,int z,int type);
static int parity_obs_cache_at(int x,int y,int z);
typedef struct {int x,z,h,biome,valid,bed,cave_y,cave_high;uint8_t plants[9];Place site;} GeoColumn;
static GeoColumn col_cache[4096];
static struct {int i,j,valid;Place p;} place_cache[256];
static unsigned discover, world_gen;
static int nfdiv(int x,int n){return x>=0?x/n:(x-n+1)/n;}
static double mix1(double a,double b,double t){return a+(b-a)*t;}
static double seeded(int x,int z,int channel){
 return (double)rnd(key(x,channel,z)^p.seed^0x91bf832du)/4294967295.0;
}
static double field2(int x,int z,int scale,int channel){
 int i=nfdiv(x,scale),j=nfdiv(z,scale);
 double u=(double)(x-i*scale)/scale,v=(double)(z-j*scale)/scale;
 u=u*u*(3-2*u);v=v*v*(3-2*v);
 return mix1(mix1(seeded(i,j,channel),seeded(i+1,j,channel),u),
             mix1(seeded(i,j+1,channel),seeded(i+1,j+1,channel),u),v);
}
static int geo_height(int x,int z){
 if(world_gen==2)return btr_height(p.seed,parity_world.villages.gen,x,z);
 double low=field2(x,z,96,11);
 double high=field2(x,z,41,12),micro=field2(x,z,13,13);
 double h=13+17*low+5.0*high+4.0*micro;
 // Starting pad is natural, with an easement out of the spawn area.
 double d=abs(x)+abs(z);if(d<35)h=fmax(h,24.-d*.12);
 return (int)floor(h);
}
static int geo_biome(int x,int z,int h){
 if(world_gen==2){
  SVWorld w=parity_world.villages;
  if(w.gen<2||w.frozen(w.ctx,btr_div(x,16),btr_div(z,16)))return btr_noise(x/40.,z/40.,p.seed)>.1?BTR_FOREST:BTR_MEADOW;
  return h<20?BTR_COAST:btr_climate(p.seed,w.gen,x,z);
 }
 if(h<=19)return BIO_COAST;
 double heat=field2(x,z,119,19),rain=field2(x,z,80,23);
 if(heat<.29)return BIO_SNOW;
 if(heat>.69)return rain<.53?BIO_DESERT:BIO_ACACIA;
 if(rain>.62)return heat>.53?BIO_CHERRY:BIO_FOREST;
 if(rain>.45&&heat<.49)return BIO_BIRCH;
 return BIO_MEADOW;
}
static int geo_skin(int biome){return biome==BIO_DESERT||biome==BIO_COAST?6:biome==BIO_SNOW?17:1;}
static int geo_log(int biome){
 switch(biome){case BIO_BIRCH:return 20;case BIO_ACACIA:return 22;case BIO_CHERRY:return 24;case BIO_SNOW:case BIO_FOREST:return 68;default:return 4;}
}
static int geo_leaves(int biome){
 switch(biome){case BIO_BIRCH:return 21;case BIO_ACACIA:return 23;case BIO_CHERRY:return 25;case BIO_SNOW:case BIO_FOREST:return 18;default:return 5;}
}
static int geo_tree(int x,int z,int biome,int h){
 if(world_gen==2)return btr_tree(p.seed,parity_world.villages.gen,x,z);
 if(h<21||abs(x)+abs(z)<7)return 0;
 unsigned chance=biome==BIO_FOREST?53:biome==BIO_BIRCH||biome==BIO_CHERRY?71:biome==BIO_SNOW||biome==BIO_ACACIA?88:143;
 if(biome==BIO_DESERT)return (rnd(key(x,32,z)^p.seed)%77==0)?2:0;
 if(biome==BIO_COAST)return 0;
 return rnd(key(x,31,z)^p.seed)%chance==0?1:0;
}
static int can_site(int x,int z,int h,int reach){
 if(h<19||h>36||abs(x)+abs(z)<14)return 0;
 int lo=h,hi=h;
 static const int shell[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
 for(int i=0;i<8;i++){
  int y=geo_height(x+shell[i][0]*reach,z+shell[i][1]*reach);if(y<lo)lo=y;if(y>hi)hi=y;
 }
 return hi-lo<=9&&lo>=15;
}
static Place plan_site(int i,int j){
 uint32_t r=rnd(key(i,58,j)^p.seed);
 int kind=r%4==0?GEOOBS:GEOVILLAGE;
 int local=i==0&&j==0;if(local)kind=GEOVILLAGE;
 int x=i*GEOSIZE+29+(int)((r>>8)%36),z=j*GEOSIZE+29+(int)((r>>18)%36);
 if(local){x=34;z=32;}
 int reach=kind==GEOOBS?6:15;
 for(int k=0;k<13;k++){
  int a=x+(k?(k%4-2)*6:0),b=z+(k?(k/4-1)*7:0);
  if(local&&k>7){a=29+(k%3)*7;b=13+(k%4)*6;}
  int y=geo_height(a,b);
  if(can_site(a,b,y,reach))return (Place){a,b,y,kind,geo_biome(a,b,y),1};
 }
 return (Place){0};
}
static Place choose_site(int i,int j){
 unsigned n=key(i,61,j)&255u;
 if(!place_cache[n].valid||place_cache[n].i!=i||place_cache[n].j!=j){
  place_cache[n].valid=1;place_cache[n].i=i;place_cache[n].j=j;place_cache[n].p=plan_site(i,j);
 }
 return place_cache[n].p;
}
static Place site_at(int x,int z){
 if(world_gen==2)return parity_site_at(x,z);
 int i=nfdiv(x,GEOSIZE),j=nfdiv(z,GEOSIZE);
 Place result=choose_site(i,j);
 if(result.valid&&abs(x-result.x)<=(result.kind==GEOOBS?6:14)&&abs(z-result.z)<=(result.kind==GEOOBS?6:14))return result;
 return (Place){0};
}
static int roof_for(int biome){
 switch(biome){case BIO_SNOW:return 69;case BIO_BIRCH:return 70;case BIO_ACACIA:return 71;case BIO_CHERRY:return 72;
 case BIO_DESERT:return 27;case BIO_FOREST:return 69;default:return 7;}
}
static int village_cell(Place v,int x,int y,int z){
 int dx=x-v.x,dz=z-v.z,py=y-v.y;
 if(py<-8)return -1;
 if(py<0)return STONE;
 if(py==0)return abs(dx)<=1||abs(dz)<=1?8:geo_skin(v.biome);
 if(abs(dx)<=1&&abs(dz)<=1){
  if(py==1&&dx==0&&dz==0)return WATER;
  if(py==1&&(abs(dx)+abs(dz)==2))return STONE;
  if(py==2&&dx==1&&dz==1)return 45;
  return AIR;
 }
 // Four buildings face the cross street; navigation stays on one elevation.
 int x1=abs(dx),z1=abs(dz);
 if(x1>=3&&x1<=10&&z1>=3&&z1<=9){
  int wall=x1==3||x1==10||z1==3||z1==9;
  if(py==5)return roof_for(v.biome);
  if(py>=1&&py<=4&&wall){
   if(z1==3&&x1==6&&py<=2)return AIR;
   if(py==2&&(x1==3||x1==10)&&z1==6)return 28;
   if((x1==3||x1==10)&&(z1==3||z1==9))return geo_log(v.biome);
   return v.biome==BIO_DESERT?26:v.biome==BIO_COAST?8:roof_for(v.biome);
  }
  if(py==1&&!wall&&x1==8&&z1==8)return dx<0&&dz>0?BENCH:dx>0&&dz>0?KILN:45;
 }
 if((x1==12&&z1%5==2)||(z1==12&&x1%5==2))return py==1?8:py==2?45:AIR;
 return AIR;
}
static int obs_cell(Place v,int x,int y,int z){
 int dx=x-v.x,dz=z-v.z,py=y-v.y;
 if(py<-9)return -1;
 if(py<0)return 3;
 if(py==0)return 64;
 if(py>6)return AIR;
 if(abs(dx)==6||abs(dz)==6){
  if(abs(dx)==6&&abs(dz)==6&&py<4)return 63;
  return AIR;
 }
 if(py==6)return abs(dx)<=3&&abs(dz)<=3?65:AIR;
 if(py==5)return 65;
 if(dz==-5&&abs(dx)<=1&&py<=3)return AIR;
 if(abs(dx)==5||abs(dz)==5)return py==3&&(abs(dx)==2||abs(dz)==2)?28:64;
 if(py==1&&dx==0&&dz==3)return CHEST;
 if(py==1&&abs(dx)==3&&abs(dz)==3)return 45;
 if(abs(dx)==3&&dz==1){if(py==1)return 65;if(py==2)return 58;}
 return AIR;
}
static int geo_cave_natural(int x,int z,int h,int *bottom,int *top){
 int i=nfdiv(x,CAVEGRID),j=nfdiv(z,CAVEGRID);
 uint32_t r=rnd(key(i,66,j)^p.seed);
 int cx=i*CAVEGRID+23+(int)((r>>9)%16),cz=j*CAVEGRID+7+(int)(r%11);
 int start=geo_height(cx,cz),d=z-cz;
 if(start<21||d<0||d>47)return 0;
 int offset=(int)(sin((d+((r>>20)&3))*0.18)*3.2)-(int)(sin(((r>>20)&3)*.18)*3.2);
 int local=x-cx-offset,low=start-1-(d<28?d:28)/2;
 if(low<5)low=5;
 int width=d>=24&&d<=32?3:1;
 // Once under cover, a lateral gallery branches off the meandering passage.
 int lateral=d>=20&&d<=24&&local>=0&&local<10;
 if(abs(local)>width&&!lateral)return 0;
 if(d>7&&h<low+3)return 0;
 *bottom=low;*top=low+(width>1?4:3);return 1;
}
static GeoColumn *column(int x,int z){
 unsigned idx=key(x,19,z)&4095u;GeoColumn *c=col_cache+idx;
 if(c->valid&&c->x==x&&c->z==z)return c;
 *c=(GeoColumn){0};c->valid=1;c->x=x;c->z=z;c->h=geo_height(x,z);
 c->biome=geo_biome(x,z,c->h);c->site=site_at(x,z);
 if(world_gen==2){c->bed=geo_skin(c->biome);return c;}
 if(!c->site.valid)geo_cave_natural(x,z,c->h,&c->cave_y,&c->cave_high);
 c->bed=geo_skin(c->biome);
 if(c->site.valid||c->cave_y)return c;
 if(c->biome==BIO_DESERT){if(geo_tree(x,z,c->biome,c->h)==2)c->plants[1]=c->plants[2]=19;return c;}
 for(int a=-2;a<=2;a++)for(int b=-2;b<=2;b++){
  int xx=x+a,zz=z+b,hh=geo_height(xx,zz),bio=geo_biome(xx,zz,hh),ax=abs(a),az=abs(b);
  if(hh+6<=c->h||geo_tree(xx,zz,bio,hh)!=1||site_at(xx,zz).valid)continue;
  int lo,hi;
  if(geo_cave_natural(xx,zz,hh,&lo,&hi)&&hi>hh)continue;
  for(int fy=1;fy<=6;fy++){
   int delta=hh+fy-c->h;
   if(delta<1||delta>8)continue;
   if(!a&&!b&&fy<=4)c->plants[delta]=(uint8_t)geo_log(bio);
   else if(!c->plants[delta]&&fy>=3&&ax+az<=(fy==6?1:3))c->plants[delta]=(uint8_t)geo_leaves(bio);
  }
 }
 return c;
}
static int world_voxel(int x,int y,int z){
 if(y<0)return STONE;
 if(y>63)return AIR;
 GeoColumn *c=column(x,z);int h=c->h;
 if(c->site.valid){
  int v=c->site.kind==GEOVILLAGE?village_cell(c->site,x,y,z):obs_cell(c->site,x,y,z);
  if(v>=0)return v;
 }
 if(c->cave_y&&y>=c->cave_y&&y<c->cave_high)return AIR;
 if(y<h){
  if(y>=h-2)return c->bed==6?6:2;
  unsigned k=rnd(key(x,y,z)^p.seed)%283;
  if(y>=3&&y<=h-5&&k<10)return k<3?10:k<6?9:k==6&&y<12?12:k==7&&y<15?11:13;
  if(y<14&&k>260)return 64;
  return STONE;
 }
 if(y==h)return c->bed;
 if(y<=18)return WATER;
 if(y>h+8||c->cave_y)return AIR;
 return c->plants[y-h];
}
static int obs_cache_at(int x,int y,int z){
 if(world_gen==2)return parity_obs_cache_at(x,y,z);
 if(!world_gen)return 0;
 Place s=site_at(x,z);
 return s.kind==GEOOBS&&s.valid&&x==s.x&&z==s.z+3&&y==s.y+1;
}
static Place nearest_site(int x,int z,int type) {
 if(world_gen==2)return parity_nearest_site(x,z,type);
 Place result={0};double best=1e9;
 int i=nfdiv(x,GEOSIZE),j=nfdiv(z,GEOSIZE);
 for(int a=-3;a<=3;a++)for(int b=-3;b<=3;b++){
  Place s=choose_site(i+a,j+b);if(!s.valid||s.kind!=type||abs(s.x)>2040||abs(s.z)>2040)continue;
  double d=hypot(x-s.x,z-s.z);
  if(d<best){best=d;result=s;}
 }
 return result;
}
