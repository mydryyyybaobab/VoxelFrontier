/* Include after Place and the browser world composition. Coordinates are
 * world blocks, and these selectors never alter chunk bytes. */
enum { NL_CAMP=3, NL_SURVEY_RANGE=380 };
/* Match the Go reference's scaling and rounding, even for nominal ties. */
static inline double nl_hypot(double a,double b){
 a=fabs(a);b=fabs(b);
 double hi=fmax(a,b),lo=fmin(a,b);
 if(hi==0)return 0;
 double f=lo/hi;
 volatile double squared=f*f;
 return hi*sqrt(1+squared);
}
static inline Place nl_village(SVVillage v){return (Place){v.x,v.z,v.y,GEOVILLAGE,v.biome,1};}
static inline Place nl_station(BPWorld *w,LSStation s){
 return (Place){s.x,s.z,s.y,GEOOBS,btr_climate(w->villages.seed,w->villages.gen,s.x,s.z),1};
}
static inline Place nl_camp(BPWorld *w,SCCamp c){
 return (Place){c.x,c.z,c.y,NL_CAMP,btr_climate(w->villages.seed,w->villages.gen,c.x,c.z),1};
}
static inline int nl_chest(BPWorld *w,int x,int y,int z){
 LSWorld sw=bp_stations(w);LSStation s[9];
 int n=ls_stations_around(&sw,x,z,s);
 for(int i=0;i<n;i++)if(btr_eq(ls_chest(s[i]),(BTPos){x,y,z}))return GEOOBS;
 SCCamp c[9];n=sc_camps_around(sv_camp_world(&w->villages),x,z,c);
 for(int i=0;i<n;i++)if(btr_eq(sc_camp_chest(c[i]),(BTPos){x,y,z}))return NL_CAMP;
 return 0;
}
typedef struct {int x,z;Place site;} NLNearby;
static inline int nl_near_village_visit(void *arg,SVVillage v){
 NLNearby *q=arg;
 if(abs(v.x-q->x)>30||abs(v.z-q->z)>30)return 0;
 q->site=nl_village(v);return 1;
}
/* Mirrors landmarkAt's priority/first-candidate ordering in the overworld. */
static inline Place nl_surface_landmark(BPWorld *w,int x,int z){
 if(x< -2048||x>=2048||z< -2048||z>=2048)return (Place){0};
 NLNearby q={.x=x,.z=z};
 if(sv_visit_villages(w->villages,x,z,nl_near_village_visit,&q))return q.site;
 LSWorld sw=bp_stations(w);LSStation s[9];int n=ls_stations_around(&sw,x,z,s);
 for(int i=0;i<n;i++)if(abs(s[i].x-x)<=LS_RADIUS&&abs(s[i].z-z)<=LS_RADIUS)return nl_station(w,s[i]);
 SCCamp c[9];n=sc_camps_around(sv_camp_world(&w->villages),x,z,c);
 for(int i=0;i<n;i++)if(nl_hypot(c[i].x-x,c[i].z-z)<=15)return nl_camp(w,c[i]);
 return (Place){0};
}
typedef struct {double x,z,d;int type;Place best;const Place *seen;int count;} NLSelect;
static inline void nl_consider(NLSelect *q,Place v){
 if(q->type&&q->type!=v.kind)return;
 double d=nl_hypot(v.x+.5-q->x,v.z+.5-q->z);
 if(d>q->d||(d==q->d&&q->best.valid))return;
 for(int i=0;i<q->count;i++){
  Place old=q->seen[i];if(old.valid&&old.kind==v.kind&&old.x==v.x&&old.y==v.y&&old.z==v.z)return;
 }
 q->best=v;q->d=d;
}
static inline Place nl_nearest(BPWorld *w,double px,double pz,int type,const Place *seen,int count){
 int x=(int)floor(px),z=(int)floor(pz),r=NL_SURVEY_RANGE;
 if(x< -2048||x>=2048||z< -2048||z>=2048)return (Place){0};
 SVWorld vs=w->villages;NLSelect q={px,pz,r,type,{0},seen,count};
 if(!type||type==GEOVILLAGE){
  for(size_t i=0;i<vs.legacy_count;i++){
   SVVillage v=vs.legacy[i];
   if(abs(v.x-x)<=r&&abs(v.z-z)<=r)nl_consider(&q,nl_village(v));
  }
  int g=sv_grid(vs.gen);
  for(int j=btr_div(z-r,g);j<=btr_div(z+r,g);j++)for(int i=btr_div(x-r,g);i<=btr_div(x+r,g);i++){
   SVVillage v;if(sv_village_at(vs,i,j,&v))nl_consider(&q,nl_village(v));
  }
 }
 if(!type||type==NL_CAMP){
  SCCampWorld cw=sv_camp_world(&w->villages);
  for(int j=btr_div(z-r,SC_CELL);j<=btr_div(z+r,SC_CELL);j++)for(int i=btr_div(x-r,SC_CELL);i<=btr_div(x+r,SC_CELL);i++){
   SCCamp c;if(sc_camp_at(cw,i,j,&c))nl_consider(&q,nl_camp(w,c));
  }
 }
 if(!type||type==GEOOBS){
  LSWorld sw=bp_stations(w);
  for(int j=btr_div(z-r,LS_GRID);j<=btr_div(z+r,LS_GRID);j++)for(int i=btr_div(x-r,LS_GRID);i<=btr_div(x+r,LS_GRID);i++){
   LSStation s;if(ls_station_at(&sw,i,j,&s))nl_consider(&q,nl_station(w,s));
  }
 }
 return q.best;
}
static inline int nl_arrived(Place a,double x,double y,double z){
 return a.valid&&nl_hypot(a.x+.5-x,a.z+.5-z)<=(a.kind==GEOVILLAGE?27:14)&&fabs(a.y+1-y)<=12;
}
#ifndef VF_LANDMARK_SELECTORS_ONLY
static Place parity_site_at(int x,int z){return nl_surface_landmark(&parity_world,x,z);}
static Place parity_nearest_site(int x,int z,int type){return nl_nearest(&parity_world,x,z,type,NULL,0);}
static int parity_obs_cache_at(int x,int y,int z){return nl_chest(&parity_world,x,y,z)==GEOOBS;}
#endif
