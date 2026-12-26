/* Solo farming, settlement trade, and bounded local creature simulation. */
enum { FARM_LIMIT=384, MOB_LIMIT=31, MOB_ZOMBIE=1,MOB_PIG=2,MOB_SHEEP=3,MOB_COW=4,
       TRADER_FARM=8,TRADER_SMITH=9,TRADER_FISH=10,TRADER_WOOD=11,TRADER_MASON=12, YWHEAT=35,YCARROT=36,YPOTATO=37 };
typedef struct {int x,y,z,stage;double grows;} Crop;
typedef struct {
 double x,y,z,hp,turn,cool,yaw,aggro,last_x,last_y,last_z,vy,far_time,knock_x,knock_z;
 int kind,alive,ground;
} Creature;
static Crop crops[FARM_LIMIT];
static Creature mobs[MOB_LIMIT];
static int ncrops,market_built,trade_actor=-1,mob_target=-1;
static double next_spawn,player_hit_at,player_attack_at,airless,next_farm;
static uint32_t eco_rng;
static unsigned harvest_count;
typedef struct {const char *id,*in,*give;int in_n,give_n,role;} LocalOffer;
static const LocalOffer market_offers[]={
 {"farmer_wheat","wheat","emerald",4,1,TRADER_FARM},
 {"farmer_seeds","emerald","wheat_seeds",1,6,TRADER_FARM},
 {"farmer_roots","emerald","carrot",1,3,TRADER_FARM},
 {"farmer_potato","emerald","potato",1,3,TRADER_FARM},
 {"smith_ingot","copper_ingot","emerald",3,1,TRADER_SMITH},
 {"smith_iron","emerald","iron_ingot",2,2,TRADER_SMITH},
 {"smith_pick","emerald","stone_pick",2,1,TRADER_SMITH},
 {"fish_catch","raw_fish","emerald",3,1,TRADER_FISH},
 {"fish_meal","emerald","cooked_fish",1,2,TRADER_FISH},
 {"fish_rod","emerald","fishing_rod",3,1,TRADER_FISH},
 {"wood_oak","log","emerald",8,1,TRADER_WOOD},{"wood_chest","emerald","chest",1,2,TRADER_WOOD},
 {"mason_stone","cobble","emerald",16,1,TRADER_MASON},{"mason_glass","emerald","glass",1,4,TRADER_MASON}
};

static const LocalOffer modern_offers[]={
 {"wheat_emerald","wheat","emerald",3,1,TRADER_FARM},
 {"bread","emerald","bread",1,1,TRADER_FARM},
 {"apple","emerald","apple",1,2,TRADER_FARM},
 {"carrot","emerald","carrot",1,3,TRADER_FARM},
 {"coal_emerald","coal","emerald",5,1,TRADER_MASON},
 {"cobble_emerald","cobble","emerald",32,1,TRADER_MASON},
 {"stone","emerald","stone",1,8,TRADER_MASON},
 {"glass","emerald","glass",1,4,TRADER_MASON},
 {"oak_log_emerald","log","emerald",12,1,TRADER_WOOD},
 {"birch_log_emerald","birch_log","emerald",12,1,TRADER_WOOD},
 {"spruce_log_emerald","spruce_log","emerald",12,1,TRADER_WOOD},
 {"carpenter_chest","emerald","chest",1,2,TRADER_WOOD},
 {"carpenter_door","emerald","door",1,2,TRADER_WOOD},
 {"raw_fish_emerald","raw_fish","emerald",5,1,TRADER_FISH},
 {"fisher_rod","emerald","fishing_rod",2,1,TRADER_FISH},
 {"fisher_torches","emerald","torch",1,4,TRADER_FISH}
};
static const LocalOffer *active_offers(size_t *n){
 if(world_gen==2){*n=sizeof(modern_offers)/sizeof(*modern_offers);return modern_offers;}
 *n=sizeof(market_offers)/sizeof(*market_offers);return market_offers;
}
static double parity_random(void);
static double parity_ground(int x,int z);
static int resident_trade_ok(int i);
static double erand(void){eco_rng=rnd(eco_rng+0x9e3779b9u);return (double)eco_rng/UINT32_MAX;}
static double animal_height(int kind){return kind==MOB_PIG?.73:kind==MOB_SHEEP?.95:kind==MOB_COW?1.35:1.72;}
static double ground_at(int x,int z,int estimate){
 for(int y=estimate+5;y>=estimate-6;y--){
  if(y<1||y>61)continue;
  int below=block(x,y,z);
  if(below!=1&&below!=2&&below!=3&&below!=6&&below!=7&&below!=8)continue;
  if(!solid_at(x,y+1,z)&&!solid_at(x,y+2,z)&&!is_water(block(x,y+1,z)))return y+1.001;
 }
 return -1;
}
static int soil(int x,int y,int z){int b=block(x,y,z);return b==1||b==2;}
static int farm_id(int v){return v==30||v==33||v==34||(v>=YWHEAT&&v<=YPOTATO);}
static int seedlings(const char *id){return !strcmp(id,"wheat_seeds")?YWHEAT:!strcmp(id,"carrot")?YCARROT:!strcmp(id,"potato")?YPOTATO:0;}
static int ripe(int young){return young==YWHEAT?30:young==YCARROT?33:34;}
static int crop_index(int x,int y,int z){
 for(int i=0;i<ncrops;i++)if(crops[i].x==x&&crops[i].y==y&&crops[i].z==z)return i;
 return -1;
}
static int moist(int x,int y,int z){
 for(int a=-3;a<=3;a++)for(int b=-3;b<=3;b++)
  if(abs(a)+abs(b)<=4&&(is_water(block(x+a,y,z+b))||is_water(block(x+a,y-1,z+b))))return 1;
 return 0;
}
static int plant(VFStack *held,char *msg){
 int b=seedlings(held->id),x=hit.x,y=hit.y+1,z=hit.z;
 if(!b||!hit.b||!soil(x,y-1,z)||block(x,y,z)!=AIR||hit.side_y!=y)return reply(msg,"Наведи на верх земли с пустым местом");
 if(ncrops==FARM_LIMIT)return reply(msg,"Достигнут предел грядок");
 if(!put(x,y,z,b))return reply(msg,"Здесь нельзя посадить");
 int k=crop_index(x,y,z);if(k<0)k=ncrops++;
 crops[k]=(Crop){x,y,z,b,p.time+(world_gen==2?90:(moist(x,y,z)?52:105)+18*erand())};
 pop(held,1);field_solo_site(VF_F_GARDEN,x,y,z);solo_tell(world_gen==2?"Посажено":moist(x,y,z)?"Посажено возле воды":"Посажено; рядом с водой растёт быстрее",2.1);
 return reply(msg,NULL);
}
static void farm_tick(void){
 if(p.time<next_farm)return;
 next_farm=p.time+.20;
 for(int i=ncrops-1;i>=0;i--){
  Crop *c=crops+i;
  int b=block(c->x,c->y,c->z);
  if(b!=c->stage){crops[i]=crops[--ncrops];continue;}
  if(!soil(c->x,c->y-1,c->z)){
   if(world_gen==2)harvest_remove_unsupported(c->x,c->y,c->z);
   else{put(c->x,c->y,c->z,AIR);crops[i]=crops[--ncrops];}
   continue;
  }
  if(p.time>=c->grows&&put(c->x,c->y,c->z,ripe(c->stage))&&world_gen!=2)crops[i]=crops[--ncrops];
 }
}
static int harvest_crop(int x,int y,int z,int b){
 if(!farm_id(b))return 0;
 VFStack next[VF_SLOTS];memcpy(next,p.bag,sizeof(next));
 const char *a=b==30?"wheat":b==YWHEAT?"wheat_seeds":b==YCARROT||b==33?"carrot":"potato";
 int n=b==33||b==34?2+(int)(erand()*1.999):1;
 if(!store(next,a,n)||(b==30&&!store(next,"wheat_seeds",1+(int)(erand()*1.999)))){
  solo_tell("Рюкзак полон; урожай не сорван",2);return 1;
 }
 if(put(x,y,z,AIR)){memcpy(p.bag,next,sizeof(next));if(b==30||b==33||b==34)harvest_count++;solo_tell("Урожай собран",1.6);}
 return 1;
}
static int open_path(double ax,double ay,double az,double bx,double by,double bz){
 double dx=bx-ax,dy=by-ay,dz=bz-az,L=hypot(hypot(dx,dy),dz);
 for(double t=.14;t<L-.08;t+=.15)
  if(solid_at((int)floor(ax+dx*t/L),(int)floor(ay+dy*t/L),(int)floor(az+dz*t/L)))return 0;
 return 1;
}
static double trader_dist(int i){
 Creature *a=mobs+i;return hypot(hypot(a->x-p.x,a->z-p.z),a->y-p.y);
}
static int wildlife_ray_box(V3 o,V3 d,V3 lo,V3 hi,double *reach){
 double start=0,end=*reach;
 double ov[3]={o.x,o.y,o.z},dv[3]={d.x,d.y,d.z};
 double a[3]={lo.x,lo.y,lo.z},b[3]={hi.x,hi.y,hi.z};
 for(int i=0;i<3;i++){
  if(fabs(dv[i])<1e-9){if(ov[i]<a[i]||ov[i]>b[i])return 0;continue;}
  double m=(a[i]-ov[i])/dv[i],n=(b[i]-ov[i])/dv[i];
  start=fmax(start,fmin(m,n));end=fmin(end,fmax(m,n));
  if(start>end)return 0;
 }
 *reach=start;return 1;
}
static double wildlife_ray_blocks(V3 o,V3 d,double reach){
 double ov[3]={o.x,o.y,o.z},ds[3]={d.x,d.y,d.z},n[3],dt[3];
 int b[3]={(int)floor(o.x),(int)floor(o.y),(int)floor(o.z)},step[3];
 for(int i=0;i<3;i++){
  step[i]=ds[i]>0?1:ds[i]<0?-1:0;
  n[i]=!step[i]?INFINITY:(b[i]+(step[i]>0)-ov[i])/ds[i];
  dt[i]=!step[i]?INFINITY:1/fabs(ds[i]);
 }
 double at=0;
 while(at<=reach){
  int id=block(b[0],b[1],b[2]);
  if(id!=AIR&&!is_water(id)){
   Box box[4];int count=0;
   if(is_door(id)||is_shape(id))count=geometry(id,box);
   else if(id==45)box[count++]=(Box){.34,0,.34,.66,.74,.66};
   else if(id==55)box[count++]=(Box){.24,0,.24,.76,.88,.76};
   else if(id==67){
    const Box vines[4]={{.012,0,0,.080,1,1},{.92,0,0,.988,1,1},
                       {0,0,.012,1,1,.080},{0,0,.92,1,1,.988}};
    const int wall[4][2]={{-1,0},{1,0},{0,-1},{0,1}};
    for(int i=0;i<4;i++){
     int a=block(b[0]+wall[i][0],b[1],b[2]+wall[i][1]);
     if(a!=31&&a!=32&&(bph_solid(a)||is_shape(a)))box[count++]=vines[i];
    }
    if(!count){box[count++]=(Box){.466,0,0,.534,1,1};box[count++]=(Box){0,0,.466,1,1,.534};}
   }else return at;
   int blocked=0;
   for(int i=0;i<count;i++){
    V3 lo={b[0]+box[i].ax,b[1]+box[i].ay,b[2]+box[i].az},
       hi={b[0]+box[i].bx,b[1]+box[i].by,b[2]+box[i].bz};
    if(wildlife_ray_box(o,d,lo,hi,&reach))blocked=1;
   }
   if(blocked)return reach;
  }
  int axis=n[0]<=n[1]&&n[0]<=n[2]?0:n[1]<=n[2]?1:2;
  at=n[axis];if(!step[axis])break;
  n[axis]+=dt[axis];b[axis]+=step[axis];
 }
 return INFINITY;
}
static int wildlife_sees(V3 from,V3 to){
 from.y+=1.4;to.y+=1.2;
 double x=to.x-from.x,y=to.y-from.y,z=to.z-from.z,d=hypot(hypot(x,z),y);
 return d<.001||!isfinite(wildlife_ray_blocks(from,(V3){x/d,y/d,z/d},d));
}
static int aim_creature(double limit){
 double cp=cos(last.pitch),dx=sin(last.yaw)*cp,dy=sin(last.pitch),dz=cos(last.yaw)*cp;
 double oy=p.y+p.eye,best=limit;int idx=-1;
 if(world_gen==2){
  V3 from={p.x,oy,p.z},dir={dx,dy,dz};
  best=fmin(3.3,wildlife_ray_blocks(from,dir,5));
  for(int phase=0;phase<2;phase++)for(int i=0;i<MOB_LIMIT;i++){
   Creature *a=mobs+i;int resident=i<3;
   if(resident!=phase||!a->alive||a->hp<=0||(resident&&trader_dist(i)>=36))continue;
   double r=resident?.34:a->kind==MOB_ZOMBIE?.42:.53;
   double h=resident?1.9:a->kind==MOB_ZOMBIE?1.85:a->kind==MOB_SHEEP?1.15:.95;
   if(guard_bit(a->kind)){const NDEncounter *m=nd_encounters+(a->kind-D_GUARDIAN);r=m->radius;h=m->height;}
   double t=best;
   if(wildlife_ray_box(from,dir,(V3){a->x-r,a->y,a->z-r},(V3){a->x+r,a->y+h,a->z+r},&t)&&t<best){best=t;idx=i;}
  }
  return idx;
 }

 for(int i=0;i<MOB_LIMIT;i++){
  Creature *a=mobs+i;if(!a->alive)continue;
  double x=a->x-p.x,y=a->y+animal_height(a->kind)*.6-oy,z=a->z-p.z;
  double t=x*dx+y*dy+z*dz;
  double hh=animal_height(a->kind)*.54;if(t<=0||t>=best||fabs(y-t*dy)>hh||
     hypot(x-t*dx,z-t*dz)>.38||
     !open_path(p.x,oy,p.z,p.x+dx*t,oy+dy*t,p.z+dz*t))continue;
  best=t;idx=i;
 }return idx;
}
static int trader_valid(void){
 if(world_gen==2)return p.station==VS_TRADE&&resident_trade_ok(trade_actor);
 return trade_actor>=0&&trade_actor<3&&mobs[trade_actor].alive&&trader_dist(trade_actor)<4.8&&p.station==VS_TRADE&&
 open_path(p.x,p.y+p.eye,p.z,mobs[trade_actor].x,mobs[trade_actor].y+1.3,mobs[trade_actor].z);
}
static int trade_open(int i,char *msg){
 if(i<0||i>=3||!mobs[i].alive||mobs[i].kind<TRADER_FARM||trader_dist(i)>(world_gen==2?4.5:4.8))
  return reply(msg,"Подойди к жителю");
 if(world_gen==2&&!resident_trade_ok(i))return reply(msg,"Житель прячется от зомби");
 trade_actor=i;p.station=VS_TRADE;p.workbench=0;station_idx=-1;
 return reply(msg,NULL);
}
static int buy_offer(const char *id,char *msg){
 if(!trader_valid())return reply(msg,"Подойди к торговцу");
 size_t n;const LocalOffer *offers=active_offers(&n);
 for(size_t i=0;i<n;i++){
  if(!id||strcmp(id,offers[i].id)||offers[i].role!=mobs[trade_actor].kind)continue;
  VFStack tmp[VF_SLOTS];memcpy(tmp,p.bag,sizeof(tmp));
  if(!consume(tmp,offers[i].in,offers[i].in_n))return reply(msg,"Не хватает предметов для обмена");
  if(!store(tmp,offers[i].give,offers[i].give_n))return reply(msg,"Рюкзак полон");
  memcpy(p.bag,tmp,sizeof(tmp));solo_tell("Обмен состоялся",1.8);return reply(msg,NULL);
 }
 return reply(msg,"Житель не предлагает такую сделку");
}
static double previous_x[MOB_LIMIT],previous_z[MOB_LIMIT],moving_until[MOB_LIMIT];
static int previous_kind[MOB_LIMIT];
static int visual_creature_kind(int kind){
 if(world_gen==2){if(kind==14)return 16;if(kind==15)return 14;if(kind==16)return 15;}
 return kind;
}
static void nd_actor_feedback(int i,VFActor *actor);
static void ecosystem_snapshot(VFState *out){
 out->actor_count=0;
 if(mobs[0].alive){out->market=1;out->market_x=(int)floor(mobs[0].x);out->market_z=(int)floor(mobs[0].z);}
 for(int i=0;i<MOB_LIMIT;i++){
  Creature *m=mobs+i;if(!m->alive||m->hp<=0||trader_dist(i)>=(world_gen==2?36:35.00000001))continue;
  double moved=hypot(m->x-previous_x[i],m->z-previous_z[i]);
  if(previous_kind[i]!=m->kind||moved>1.5)moving_until[i]=p.time;
  else if(moved>.006)moving_until[i]=p.time+.16;
  previous_x[i]=m->x;previous_z[i]=m->z;previous_kind[i]=m->kind;
  VFActor *a=out->actors+out->actor_count++;
  *a=(VFActor){.x=(float)m->x,.y=(float)m->y,.z=(float)m->z,.type=visual_creature_kind(m->kind),.yaw=(float)m->yaw,.moving=p.time<moving_until[i]};
  nd_actor_feedback(i,a);
 }
 out->actor_target=mob_target>=0?visual_creature_kind(mobs[mob_target].kind):0;
 if(mob_target>=0&&mobs[mob_target].alive)out->actor_hp=mobs[mob_target].hp;
 out->offer_count=0;
 if(!trader_valid())return;
 out->profession=mobs[trade_actor].kind;
 size_t n;const LocalOffer *offers=active_offers(&n);
 for(size_t i=0;i<n&&out->offer_count<VF_OFFERS;i++){
  if(offers[i].role!=out->profession)continue;
  VFOffer *o=out->offers+out->offer_count++;
  snprintf(o->id,sizeof(o->id),"%s",offers[i].id);
  snprintf(o->in.id,sizeof(o->in.id),"%s",offers[i].in);o->in.count=offers[i].in_n;
  snprintf(o->out.id,sizeof(o->out.id),"%s",offers[i].give);o->out.count=offers[i].give_n;
 }
}
/* The flat village routes mirror the server's bounded cardinal search.
   Keep route state separate from spawn identity: a resident is not a stall marker. */
enum { RESIDENTS=3, WALK_RADIUS=12, WALK_SIDE=51, WALK_CELLS=WALK_SIDE*WALK_SIDE };
typedef struct {
 short path[WALK_CELLS];
 int count,next,refuge,door,inside,leaving;
 double wait,speed,panic,rest;
 uint32_t rand;
} ResidentWalk;
static ResidentWalk resident_walk[RESIDENTS];
static Place resident_site;
static SVVillage resident_plan;
static int resident_trade_ok(int i){
 return i>=0&&i<2&&mobs[i].alive&&mobs[i].hp>0&&resident_walk[i].panic<=0&&
        resident_walk[i].rest<=0&&trader_dist(i)<4.5;
}
static void resident_clear(void){
 memset(resident_walk,0,sizeof(resident_walk));memset(&resident_site,0,sizeof(resident_site));
 memset(&resident_plan,0,sizeof(resident_plan));
}
static int resident_role(Place site,int i){
 if(i==0)return TRADER_FARM;
 if(world_gen==2){
  if(site.biome==BTR_COAST)return TRADER_FISH;
  if(site.biome==BIO_DESERT||site.biome==BIO_ACACIA)return TRADER_MASON;
  if(site.biome==BIO_FOREST||site.biome==BIO_BIRCH||site.biome==BIO_SNOW||site.biome==BIO_CHERRY)return TRADER_WOOD;
  static const int roles[]={TRADER_MASON,TRADER_WOOD,TRADER_FISH};
  return roles[btr_hash(site.x,site.y,site.z,0)%3];
 }
 if(i==1)return TRADER_SMITH;
 if(site.biome==BIO_DESERT||site.biome==BIO_ACACIA)return TRADER_MASON;
 if(site.biome==BIO_FOREST||site.biome==BIO_BIRCH||site.biome==BIO_SNOW||site.biome==BIO_CHERRY)return TRADER_WOOD;
 return TRADER_FISH;
}
static void resident_bind(Place site){
 resident_clear();resident_site=site;
 for(int i=0;i<RESIDENTS;i++){
  ResidentWalk *w=&resident_walk[i];
  w->door=w->refuge=-1;
  w->rand=rnd(p.seed^key(site.x,i,site.z)^0x4cca32b1u);
  w->wait=p.time+.25+i*.45;
  if(mobs[i].alive)mobs[i].kind=resident_role(site,i);
 }
}
static double resident_random(ResidentWalk *w){
 w->rand=rnd(w->rand+0x9e3779b9u);return w->rand/(UINT32_MAX+1.);
}
static int resident_radius(void){return world_gen==2?25:WALK_RADIUS;}
static int resident_cell(int x,int z){
 x-=resident_site.x;z-=resident_site.z;
 int r=resident_radius();
 if(abs(x)>r||abs(z)>r)return -1;
 return (z+25)*WALK_SIDE+x+25;
}
static int resident_x(int cell){return resident_site.x+cell%WALK_SIDE-25;}
static int resident_z(int cell){return resident_site.z+cell/WALK_SIDE-25;}
static int resident_walkable(int x,int z){
 int y=resident_site.y+1,b=block(x,y-1,z);
 if(world_gen==2)return y>=1&&y<64&&world_coord(x,z)&&
  !is_door(b)&&solid_at(x,y-1,z)&&!solid_at(x,y,z)&&!solid_at(x,y+1,z)&&!is_water(block(x,y,z));
 return !is_door(b)&&(!is_shape(b)||shape_state(b)==1||shape_state(b)==2)&&
   solid_at(x,y-1,z)&&!is_water(block(x,y,z))&&!collision(x+.5,y+.001,z+.5,1.72);
}
static int resident_clear_space(const Creature *m,double x,double z){
 if(fabs(p.y-m->y)<1.7&&hypot(x-p.x,z-p.z)<.58)return 0;
 for(int i=0;i<RESIDENTS;i++){
  const Creature *q=&mobs[i];
  if(q!=m&&q->alive&&fabs(q->y-m->y)<1.7&&hypot(q->x-x,q->z-z)<.58)return 0;
 }
 return 1;
}
static int resident_search(int start,int allowed,short parent[WALK_CELLS],short queue[WALK_CELLS]){
 for(int i=0;i<WALK_CELLS;i++)parent[i]=-1;
 int count=1;queue[0]=(short)start;parent[start]=(short)start;
 int sx=resident_x(start),sz=resident_z(start);
 for(int i=0;i<count;i++){
  int at=queue[i],x=resident_x(at),z=resident_z(at);
  if(world_gen!=2&&abs(x-sx)+abs(z-sz)>=14)continue;
  for(int j=0;j<4;j++){
   int xx=x+cardinal[j][0],zz=z+cardinal[j][1],next=resident_cell(xx,zz);
   if(next>=0&&parent[next]<0&&(next==allowed||resident_walkable(xx,zz))){
    parent[next]=(short)at;queue[count++]=(short)next;
   }
  }
 }
 return count;
}
static void resident_route(ResidentWalk *w,int start,int goal,const short *parent){
 w->count=w->next=0;
 for(int c=goal;c!=start;c=parent[c])w->path[w->count++]=(short)c;
 for(int a=0,b=w->count-1;a<b;a++,b--){short t=w->path[a];w->path[a]=w->path[b];w->path[b]=t;}
}
static void resident_path(ResidentWalk *w,int start){
 short parent[WALK_CELLS],queue[WALK_CELLS];
 if(world_gen==2){
  for(int tries=0;tries<6;tries++){
   int x=resident_x(start)+(int)(parity_random()*19)-9;
   int z=resident_z(start)+(int)(parity_random()*19)-9;
   int goal=resident_cell(x,z);
   if(goal<0||goal==start||hypot(x-resident_site.x,z-resident_site.z)>22||!resident_walkable(x,z))continue;
   resident_search(start,-1,parent,queue);
   if(parent[goal]<0)continue;
   resident_route(w,start,goal,parent);return;
  }
  return;
 }

 int count=resident_search(start,-1,parent,queue);
 if(count<2)return;
 resident_route(w,start,queue[1+(int)(resident_random(w)*(count-1))],parent);
}
static int resident_line(const Creature *m,const Creature *n){
 if(world_gen==2)return wildlife_sees((V3){m->x,m->y,m->z},(V3){n->x,n->y,n->z});
 double dx=n->x-m->x, dy=n->y+1.2-(m->y+1.4),dz=n->z-m->z,len=hypot(hypot(dx,dy),dz);
 if(len<.001)return 1;
 int steps=(int)ceil(len/.04);
 for(int i=1;i<=steps;i++){
  double a=(double)i/steps,x=m->x+dx*a,y=m->y+1.4+dy*a,z=m->z+dz*a;
  int ix=(int)floor(x),iy=(int)floor(y),iz=(int)floor(z),b=block(ix,iy,iz);
  if(is_door(b)||is_shape(b)){if(point_inside(b,x-ix,y-iy,z-iz))return 0;}
  else if(b!=67&&solid_at(ix,iy,iz))return 0;
 }
 return 1;
}
static int resident_danger(const Creature *m,const ResidentWalk *w){
 for(int j=RESIDENTS;j<MOB_LIMIT;j++){
  const Creature *q=mobs+j;if(!q->alive||q->hp<=0||q->kind!=MOB_ZOMBIE)continue;
  if(w->door>=0&&(w->panic>0||w->inside||w->leaving)&&
     hypot(hypot(q->x-resident_x(w->door)-.5,q->z-resident_z(w->door)-.5),
           q->y-(world_gen==2?resident_site.y+1.01:m->y))<20)return 1;
  if(hypot(hypot(q->x-m->x,q->z-m->z),q->y-m->y)<11&&resident_line(m,q))return 1;
 }
 return 0;
}
static int resident_door(ResidentWalk *w,int open){
 if(w->door<0)return 1;
 int x=resident_x(w->door),z=resident_z(w->door),y=resident_site.y+1,b=block(x,y,z);
 if(!is_door(b))return resident_walkable(x,z);
 if(b>=50||block(x,y+1,z)!=b+4)return 0;
 if((b>=48)==open)return 1;
 int next=open?b+2:b-2;

 if(world_gen==2){
  Box shapes[2];geometry(next,shapes);Box a=shapes[0];
  BPhVec at={p.x,p.y,p.z};double h=p.eye<=1.28?1.5:1.8;
  if(bph_overlap(at,.29,h,x+a.ax,y,z+a.az,x+a.bx,y+2,z+a.bz))return 0;
  for(int j=0;j<MOB_LIMIT;j++){
   const Creature *q=mobs+j;if(!q->alive)continue;
   at=(BPhVec){q->x,q->y,q->z};
   double r=j<2?.32:q->kind==MOB_ZOMBIE?.42:.53;
   h=j<2?1.9:q->kind==MOB_ZOMBIE?1.85:q->kind==MOB_SHEEP?1.15:.95;
   if(bph_overlap(at,r,h,x+a.ax,y,z+a.az,x+a.bx,y+2,z+a.bz))return 0;
  }
  return put_door_pair(x,y,z,next);
 }
 if(shape_overlap(next,x,y,z,p.x,p.y,p.z,p.eye+.18)||
    shape_overlap(next+4,x,y+1,z,p.x,p.y,p.z,p.eye+.18))return 0;
 for(int j=0;j<MOB_LIMIT;j++){
  const Creature *q=mobs+j;double h=j<RESIDENTS?1.72:animal_height(q->kind);
  if(q->alive&&(shape_overlap(next,x,y,z,q->x,q->y,q->z,h)||
    shape_overlap(next+4,x,y+1,z,q->x,q->y,q->z,h)))return 0;
 }
 return put_door_pair(x,y,z,next);
}
/* Current C house entrances are on the short side of each of four lots.
   Substitute the exact frontier house plans when the Go layout port is active. */
static void resident_seek_refuge(Creature *m,ResidentWalk *w,int start){
 short parent[WALK_CELLS],queue[WALK_CELLS];
 double best=INFINITY;
 for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2){
  int x=resident_site.x+a*6,z=resident_site.z+b*3,hz=z+b;
  int door=resident_cell(x,z),home=resident_cell(x,hz),block_id=block(x,resident_site.y+1,z);
  if(home<0||door<0||!resident_walkable(x,hz)||(!is_door(block_id)&&!resident_walkable(x,z)))continue;
  int occupied=0;
  for(int j=0;j<RESIDENTS;j++)if(resident_walk+j!=w&&mobs[j].alive&&
    (resident_walk[j].door==door||((int)floor(mobs[j].x)==x&&(int)floor(mobs[j].z)==hz)))occupied=1;
  double d=hypot(x+.5-m->x,hz+.5-m->z);
  if(occupied||d>=best)continue;
  resident_search(start,door,parent,queue);
  if(parent[home]<0)continue;
  resident_route(w,start,home,parent);
  if(start==home){w->path[0]=(short)home;w->count=1;}
  best=d;w->door=door;w->refuge=home;
 }
}
static SXPlan resident_house_plan(void){
 if(resident_plan.layout>=SV_CROSSROAD_GEN)return sx_plan(resident_plan);
 if(resident_plan.layout>=8)return sl_plan(resident_plan);
 return sl_frontier7_plan(resident_plan);
}
static void resident_modern_refuge(Creature *m,ResidentWalk *w,int start){
 short parent[WALK_CELLS],queue[WALK_CELLS];
 double best=INFINITY;
 SXPlan plan=resident_house_plan();
 for(size_t i=0;i<plan.house_count;i++){
  SXHouse h=plan.houses[i];int dx=0,dz=h.d,hx=0,hz=h.d-1;
  sx_rotate(&dx,&dz,h.facing);sx_rotate(&hx,&hz,h.facing);
  dx+=resident_site.x+h.x;dz+=resident_site.z+h.z;
  hx+=resident_site.x+h.x;hz+=resident_site.z+h.z;
  int door=resident_cell(dx,dz),home=resident_cell(hx,hz);
  if(door<0||home<0||!resident_walkable(hx,hz))continue;
  double d=hypot(hypot(hx+.5-m->x,hz+.5-m->z),resident_site.y+1.01-m->y);
  if(d>=best||(!is_door(block(dx,resident_site.y+1,dz))&&!resident_walkable(dx,dz)))continue;
  resident_search(start,door,parent,queue);
  if(parent[home]<0)continue;
  resident_route(w,start,home,parent);
  if(start==home){w->path[0]=(short)home;w->count=1;}
  best=d;w->door=door;w->refuge=home;
 }
}
static BTPos resident_anchor(Place site,int i){
 return (BTPos){site.x+(i?3:-3),site.y+1,site.z};
}
static void resident_modern_spawn(Place site,int i){
 BTPos a=resident_anchor(site,i);
 memset(&resident_walk[i],0,sizeof resident_walk[i]);
 resident_walk[i].door=resident_walk[i].refuge=-1;
 mobs[i]=(Creature){.x=a.x+.5,.y=a.y+.01,.z=a.z+.5,.hp=20,.kind=resident_role(site,i),.alive=1};
}
static void resident_modern_tick(double dt){
 if(!resident_site.valid||in_depths()||hypot(p.x-resident_site.x,p.z-resident_site.z)>42)return;
 for(int i=0;i<2;i++){
  Creature *m=mobs+i;ResidentWalk *w=resident_walk+i;
  if(w->rest>0){
   w->rest-=dt;
   if(w->rest<=0){
    m->alive=0;w->rest=0;
    /* The host deletes this walker at the end of rest; the next tick respawns it. */
   }
   continue;
  }
  if(!m->alive){resident_modern_spawn(resident_site,i);m=mobs+i;}
  int cell=resident_cell((int)floor(m->x),(int)floor(m->z));
  if(cell<0)continue;
  if(resident_danger(m,w)){
   if(i==trade_actor&&p.station==VS_TRADE){p.station=VS_NONE;trade_actor=-1;}
   if(w->leaving)w->inside=0;
   if(w->panic<=0||w->leaving){w->count=w->next=0;w->wait=0;w->leaving=0;}
   w->panic=5;
  }else w->panic=fmax(0,w->panic-dt);
  if(w->next==w->count&&w->door>=0&&cell==w->refuge&&
     hypot(m->x-resident_x(cell)-.5,m->z-resident_z(cell)-.5)<.08){
   w->inside=1;if(!w->leaving)resident_door(w,0);
  }
  if(w->panic>0&&w->inside&&!w->leaving){w->speed=0;continue;}
  if(w->panic<=0&&i==trade_actor&&p.station==VS_TRADE&&trader_valid()){
   m->yaw=atan2(p.x-m->x,p.z-m->z);w->speed=0;continue;
  }
  if(w->wait>0){w->wait-=dt;w->speed=0;continue;}
  if(w->next==w->count){
   if(w->inside&&w->door>=0){
    int exit=resident_cell(2*resident_x(w->door)-resident_x(w->refuge),2*resident_z(w->door)-resident_z(w->refuge));
    short parent[WALK_CELLS],queue[WALK_CELLS];
    resident_search(cell,w->door,parent,queue);
    if(exit>=0&&parent[exit]>=0)resident_route(w,cell,exit,parent);
    w->leaving=1;
   }else if(w->panic>0)resident_modern_refuge(m,w,cell);
   if(w->next==w->count&&!w->inside){
    if(w->panic==0){resident_door(w,0);w->door=w->refuge=-1;}
    resident_path(w,cell);
   }
   if(w->next==w->count){w->wait=.6;continue;}
  }
  int next=w->path[w->next],x=resident_x(next),z=resident_z(next);
  if(next==w->door&&!resident_door(w,1)){w->wait=.25;continue;}
  if(!resident_walkable(x,z)){w->count=w->next=0;w->wait=.3;continue;}
  double dx=x+.5-m->x,dz=z+.5-m->z,dist=hypot(dx,dz);
  w->speed+=((w->panic>0?3.45:1.15)-w->speed)*(1-exp(-dt*8));
  double step=w->speed*dt;
  if(dist<=step){
   m->x=x+.5;m->z=z+.5;
   if(++w->next==w->count){
    if(w->leaving){resident_door(w,0);w->inside=w->leaving=0;w->door=w->refuge=-1;}
    if(w->panic==0)w->wait=.6+parity_random()*2;
   }
  }else{
   double turn=remainder(atan2(dx,dz)-m->yaw,6.283185307179586);
   m->yaw+=fmax(-dt*4,fmin(dt*4,turn));
   double xx=m->x+dx/dist*step,zz=m->z+dz/dist*step;
   if(bph_box(parity_physics(),(BPhVec){xx,m->y,zz},.32,1.9)){
    w->count=w->next=0;w->wait=.5;w->speed=0;continue;
   }
   m->x=xx;m->z=zz;
  }
 }
}
static struct {int valid,cx,cz,n;SVVillage candidates[9];} resident_near;
static unsigned modern_frame;
static int resident_collect(void *unused,SVVillage v){
 (void)unused;
 if(resident_near.n>=9)return 1;
 resident_near.candidates[resident_near.n++]=v;
 return 0;
}
static void resident_modern_sync(void){
 int x=(int)p.x,z=(int)p.z;
 int g=sv_grid(parity_world.villages.gen),cx=btr_div(x,g),cz=btr_div(z,g);
 if(!resident_near.valid||resident_near.cx!=cx||resident_near.cz!=cz){
  resident_near.valid=1;resident_near.cx=cx;resident_near.cz=cz;resident_near.n=0;
  sv_visit_villages(parity_world.villages,x,z,resident_collect,NULL);
 }
 const SVVillage *selected=NULL;double nearest=42;
 if(!in_depths()&&!solo_afk())for(int i=0;i<resident_near.n;i++){
  const SVVillage *v=&resident_near.candidates[i];double d=hypot(p.x-v->x,p.z-v->z);
  if(d<=nearest&&(!selected||d<nearest)){selected=v;nearest=d;}
 }
 if(selected&&resident_site.valid&&selected->x==resident_site.x&&selected->z==resident_site.z)return;
 if(!selected&&!resident_site.valid)return;
 resident_clear();memset(mobs,0,RESIDENTS*sizeof(mobs[0]));
 if(p.station==VS_TRADE){p.station=VS_NONE;trade_actor=-1;}
 if(selected){
  resident_plan=*selected;resident_site=nl_village(*selected);
  for(int j=0;j<2;j++)resident_modern_spawn(resident_site,j);
 }
}
static void resident_tick(double dt){
 if(world_gen==2){resident_modern_tick(dt);return;}
 if(!resident_site.valid||in_depths()||hypot(p.x-resident_site.x,p.z-resident_site.z)>42)return;
 for(int i=0;i<RESIDENTS;i++){
  Creature *m=mobs+i;ResidentWalk *w=resident_walk+i;
  if(!m->alive)continue;
  int danger=resident_danger(m,w);
  if(danger){
   if(i==trade_actor&&p.station==VS_TRADE){p.station=VS_NONE;trade_actor=-1;}
   if(w->leaving)w->inside=0;
   if(w->panic<=0||w->leaving){w->count=w->next=0;w->wait=0;w->leaving=0;}
   w->panic=5;
  }else w->panic=fmax(0,w->panic-dt);
  if(w->panic>0&&w->inside&&!w->leaving){w->speed=0;resident_door(w,0);continue;}
  if(w->panic<=0&&i==trade_actor&&p.station==VS_TRADE&&trader_valid()){
   m->yaw=atan2(p.x-m->x,p.z-m->z);w->speed=0;continue;
  }
  if(w->wait>p.time)continue;
  int cell=resident_cell((int)floor(m->x),(int)floor(m->z));
  if(cell<0)continue;
  if(w->next==w->count){
   if(w->inside&&w->door>=0){
    int exit=resident_cell(2*resident_x(w->door)-resident_x(w->refuge),2*resident_z(w->door)-resident_z(w->refuge));
    short parent[WALK_CELLS],queue[WALK_CELLS];
    resident_search(cell,w->door,parent,queue);
    if(exit>=0&&parent[exit]>=0&&cell!=exit){resident_route(w,cell,exit,parent);w->leaving=1;}
   }else if(w->panic>0)resident_seek_refuge(m,w,cell);
   else{resident_door(w,0);w->door=w->refuge=-1;}
   if(w->next==w->count&&!w->inside)resident_path(w,cell);
   if(w->next==w->count){w->wait=p.time+1.;continue;}
   /* Route turns through cell centres, so a diagonal cannot clip a corner. */
   if(hypot(m->x-(resident_x(cell)+.5),m->z-(resident_z(cell)+.5))>.025&&w->count<WALK_CELLS){
    memmove(w->path+1,w->path,(size_t)w->count*sizeof(w->path[0]));
    w->path[0]=(short)cell;w->count++;
   }
  }
  int goal=w->path[w->next],x=resident_x(goal),z=resident_z(goal);
  if(goal==w->door&&!resident_door(w,1)){w->wait=p.time+.25;w->speed=0;continue;}
  double dx=x+.5-m->x,dz=z+.5-m->z,dist=hypot(dx,dz);
  w->speed+=((w->panic>0?3.45:1.15)-w->speed)*(1-exp(-dt*8));
  double scale=dist<1e-7?0:fmin(1,w->speed*dt/dist),xx=m->x+dx*scale,zz=m->z+dz*scale;
  if((goal!=w->door&&!resident_walkable(x,z))||collision(xx,m->y,zz,1.72)||!resident_clear_space(m,xx,zz)){
   w->count=w->next=0;w->speed=0;w->wait=p.time+.35+.65*resident_random(w);continue;
  }
  if(dist>1e-7){
   double turn=remainder(atan2(dx,dz)-m->yaw,6.283185307179586);
   m->yaw+=fmax(-dt*4,fmin(dt*4,turn));
  }
  m->x=xx;m->z=zz;
  if(scale>=1||dist<1e-7){
   if(++w->next==w->count){
    if(w->leaving){resident_door(w,0);w->inside=w->leaving=0;w->door=w->refuge=-1;}
    else if(w->panic>0&&goal==w->refuge){w->inside=1;resident_door(w,0);}
    if(w->panic<=0){w->wait=p.time+.6+2*resident_random(w);w->speed=0;}
   }
  }
 }
}
static void eco_init(int new_world){
 memset(&resident_near,0,sizeof resident_near);modern_frame=0;
 memset(previous_kind,0,sizeof(previous_kind));
 ncrops=0;harvest_count=0;memset(mobs,0,sizeof(mobs));resident_clear();trade_actor=mob_target=-1;
 eco_rng=p.seed^0xbb64342fu;airless=0;next_farm=next_spawn=0;player_hit_at=player_attack_at=0;
 market_built=new_world;
}
static void village_stall(int x,int z,int y,int role){
 int marker=role==TRADER_SMITH?8:7;
 for(int a=-2;a<=2;a++)for(int b=-1;b<=2;b++)put(x+a,y-1,z+b,b==2?marker:6);
 for(int j=0;j<3;j++){put(x-2,y+j,z+2,4);put(x+2,y+j,z+2,4);}
 for(int a=-2;a<=2;a++)for(int b=0;b<=2;b++)put(x+a,y+3,z+b,marker);
 put(x,y,z+2,role==TRADER_SMITH?KILN:role==TRADER_FARM?BENCH:45);
}
static void stock_village(Place site){
 memset(mobs,0,RESIDENTS*sizeof(mobs[0]));resident_bind(site);
 for(int i=0;i<RESIDENTS;i++){
  int ax=site.x+(i==0?-5:i==1?5:0),az=site.z+(i==2?5:0);
  for(int r=0;r<=WALK_RADIUS&&!mobs[i].alive;r++)for(int z=-r;z<=r&&!mobs[i].alive;z++)for(int x=-r;x<=r&&!mobs[i].alive;x++){
   if(abs(x)!=r&&abs(z)!=r)continue;
   int xx=ax+x,zz=az+z;
   if(resident_cell(xx,zz)<0||!resident_walkable(xx,zz))continue;
   Creature a={.x=xx+.5,.z=zz+.5,.y=site.y+1.001,.kind=resident_role(site,i),.alive=1,.hp=20};
   if(resident_clear_space(&a,a.x,a.z))mobs[i]=a;
  }
 }
}
static Place saved_village(void){
 Place s={0};
 for(int i=0;i<RESIDENTS;i++)if(mobs[i].alive){
  Creature *m=mobs+i;Place q=site_at((int)floor(m->x),(int)floor(m->z));
  if(!q.valid||q.kind!=GEOVILLAGE||fabs(m->y-q.y-1.001)>.01)return (Place){0};
  if(s.valid&&(q.x!=s.x||q.z!=s.z))return (Place){0};
  s=q;
 }
 return s;
}
static void build_traders(int found_new){
 if(world_gen==2){
  /* Go walkers are transient; old positional fields remain in the file format. */
  memset(mobs,0,RESIDENTS*sizeof mobs[0]);resident_modern_sync();return;
 }
 if(world_gen){
  Place s=saved_village();
  if(s.valid)resident_bind(s);
  else {
   s=nearest_site((int)floor(p.x),(int)floor(p.z),GEOVILLAGE);
   if(s.valid)stock_village(s);
  }
  return;
 }
 for(int i=0;i<3;i++){
  if(mobs[i].alive)continue;
  int x=-9+9*i,z=18;
  double y=-1;
  for(int radius=0;radius<=31&&y<0;radius++)for(int dz=-radius;dz<=radius&&y<0;dz++)for(int dx=-radius;dx<=radius&&y<0;dx++){
   if(abs(dx)!=radius&&abs(dz)!=radius)continue;
   int cx=-9+9*i+dx,cz=18+dz;
   if(abs(cx)+abs(cz)<9)continue;
   int near_stall=0;
   for(int k=0;k<i;k++)if(mobs[k].alive&&hypot(cx+.5-mobs[k].x,cz+.5-mobs[k].z)<7)near_stall=1;
   if(near_stall)continue;
   double yy=ground_at(cx,cz,terr(cx,cz));
   if(yy<20||solid_at(cx,(int)yy,cz-1)||solid_at(cx,(int)yy+1,cz-1))continue;
   x=cx;z=cz;y=yy;
  }
  if(y<0)continue;
  if(found_new)village_stall(x,z,(int)y,TRADER_FARM+i);
  mobs[i]=(Creature){.x=x+.5,.y=y,.z=z+.5,.hp=20,.kind=TRADER_FARM+i,.alive=1};
 }
}
static void guard_defeated(int kind);
static inline void nd_runtime_hit(int kind);
static int night(void){return fmod(p.time,600.0)>300.0;}
static void maybe_spawn(void){
 if(in_depths()||p.time<next_spawn)return;
 next_spawn=p.time+2.1;
 int animal=0,zombie=0,free_slot=-1;
 for(int i=3;i<MOB_LIMIT;i++){
  Creature *m=mobs+i;
  if(!m->alive){if(free_slot<0)free_slot=i;continue;}
  double d=trader_dist(i);
  if(world_gen!=2&&(d>48||(m->kind==MOB_ZOMBIE&&!night()&&d>12))){m->alive=0;if(free_slot<0)free_slot=i;continue;}
  if(m->kind==MOB_ZOMBIE)zombie++;else animal++;
 }
 if(free_slot<0)return;
 int k=night()&&zombie<5&&(animal>=5||erand()<.6)?MOB_ZOMBIE:animal<9?MOB_PIG+(int)(erand()*2.999):0;
 if(!k)return;
 for(int j=0;j<13;j++){
  double a=6.2831853*erand(),r=(k==MOB_ZOMBIE?12:8)+erand()*13;
  int x=(int)floor(p.x+sin(a)*r),z=(int)floor(p.z+cos(a)*r);
  double y=ground_at(x,z,terr(x,z));if(y<0||fabs(y-p.y)>12)continue;
  mobs[free_slot]=(Creature){.x=x+.5,.y=y,.z=z+.5,.hp=k==MOB_ZOMBIE?(world_gen==2?18:20):k==MOB_COW?12:9,.turn=p.time,.kind=k,.alive=1};break;
 }
}
static int mob_strike(void){
 if(mob_target<0||!mobs[mob_target].alive)return 0;
 Creature *m=mobs+mob_target;
 if(m->kind>=TRADER_FARM&&m->kind<=TRADER_MASON)return 1; // Traders cannot be killed by a stray click.
 if(p.time<player_attack_at)return 1;
 player_attack_at=p.time+(world_gen==2?.75:.52);
 VFStack *s=p.bag+last.slot;
 int weapon=strstr(s->id,"_sword")||strstr(s->id,"_axe")||!strcmp(s->id,"depths_blade");
 const WebTool *t=item_tool(s->id);double damage=weapon&&t?t->damage:1;
 int critical=!grounded&&vy<-.1&&!water_at(p.x,p.y+.65,p.z);
 if(critical)damage*=1.5;
 m->hp-=damage;p.strike_damage=damage;p.critical=critical;p.strike_seq++;
 if(s->durability&&(world_gen!=2||strcmp(s->id,"fishing_rod"))&&--s->durability==0)pop(s,1);
 if(world_gen!=2){m->turn=p.time+2.8;m->yaw=atan2(m->x-p.x,m->z-p.z);}
 if(world_gen==2){
  double dx=m->x-p.x,dz=m->z-p.z,d=hypot(dx,dz);
  m->knock_x=d<.001?0:dx/d*4.8;m->knock_z=d<.001?4.8:dz/d*4.8;m->vy=3.2;
  m->last_x=p.x;m->last_y=p.y;m->last_z=p.z;m->aggro=8;
 }
 if(m->hp>0&&guard_bit(m->kind))nd_runtime_hit(m->kind);
 if(m->hp<=0){
  if(guard_bit(m->kind))guard_defeated(m->kind);
  else if(world_gen==2){
   VFStack item={.count=m->kind==MOB_SHEEP?2:1};
   snprintf(item.id,sizeof(item.id),"%s",m->kind==MOB_SHEEP?"wool":m->kind==MOB_ZOMBIE?"coal":"raw_meat");
   if(m->kind==MOB_SHEEP){VFStack meat={.id="raw_meat",.count=1};add_drop(meat,m->x,m->y,m->z,0);}
   add_drop(item,m->x,m->y,m->z,0);
  }else{
   if(m->kind==MOB_SHEEP){loot_item("wool",1);loot_item("raw_meat",1);}
   if(m->kind==MOB_PIG||m->kind==MOB_COW)loot_item("raw_meat",m->kind==MOB_COW?3:2);
  }
  m->alive=0;mob_target=-1;
 }
 return 1;
}
/* Return the nearest visible resident, the player (-2), or none (-1).
 * Equal distances leave the player selected, as in Game.zombieTarget. */
static int modern_zombie_target(const Creature *m,double *distance){
 double radius=m->aggro>0?14:10,best=18;int target=-1;
 V3 here={m->x,m->y,m->z};
 double d=hypot(hypot(m->x-p.x,m->z-p.z),m->y-p.y);
 if(!solo_afk()&&d<radius&&wildlife_sees(here,(V3){p.x,p.y,p.z})){target=-2;best=d;}
 for(int i=0;i<2;i++){
  const Creature *q=mobs+i;if(!q->alive||q->hp<=0||resident_walk[i].rest>0)continue;
  d=hypot(hypot(m->x-q->x,m->z-q->z),m->y-q->y);
  if(d<radius&&d<best&&resident_line(m,q)){target=i;best=d;}
 }
 *distance=best;return target;
}
static void modern_mob_size(int kind,double *r,double *h,double *hp){
 *r=.53;*h=.95;*hp=8;
 if(kind==MOB_ZOMBIE){*r=.42;*h=1.85;*hp=18;}
 else if(kind==MOB_SHEEP){*h=1.15;*hp=10;}
}
static double mob_distance(double x,double y,double z,const Creature *m){
 double dx=x-m->x,dy=y-m->y,dz=z-m->z;return sqrt(dx*dx+dy*dy+dz*dz);
}
/* The host moves a mob clear of the player instead of undoing the player's
 * step. Use the same minimum-penetration axis and one fallback axis. */
static void modern_push_mobs(void){
 double ph=p.eye<1.5?1.5:1.8;
 for(int i=3;i<MOB_LIMIT-4;i++){
  Creature *m=mobs+i;if(!m->alive)continue;
  double r,h,hp;modern_mob_size(m->kind,&r,&h,&hp);
  double dx=m->x-p.x,dz=m->z-p.z,px=r+.29-fabs(dx),pz=r+.29-fabs(dz);
  if(px<=0||pz<=0||m->y>=p.y+ph||m->y+h<=p.y)continue;
  BPhVec options[2]={{m->x+(dx<0?-1:1)*(px+.015),m->y,m->z},{m->x,m->y,m->z+(dz<0?-1:1)*(pz+.015)}};
  int first=pz<px;
  for(int n=0;n<2;n++){
   BPhVec q=options[first^n];
   if(bph_box(parity_physics(),q,r,h))continue;
   int occupied=0;
   for(int j=3;j<MOB_LIMIT-4;j++){
    Creature *o=mobs+j;if(o==m||!o->alive)continue;
    double rr,hh,ehp;modern_mob_size(o->kind,&rr,&hh,&ehp);
    if(fabs(q.x-o->x)<r+rr&&fabs(q.z-o->z)<r+rr&&q.y<o->y+hh&&q.y+h>o->y){occupied=1;break;}
   }
   if(!occupied){m->x=q.x;m->z=q.z;break;}
  }
 }
}
static void modern_compact(void){
 int j=3;
 for(int i=3;i<MOB_LIMIT-4;i++){
  if(!mobs[i].alive)continue;
  if(j!=i){mobs[j]=mobs[i];mobs[i].alive=0;}
  j++;
 }
}
static int modern_surface_spawn(void){
 if(in_depths()||solo_afk())return 0;
 int slot=3;while(slot<MOB_LIMIT-4&&mobs[slot].alive)slot++;
 if(slot==MOB_LIMIT-4)return 0;
 (void)parity_random(); /* Go still draws the selected player with one active player. */
 double angle=parity_random()*6.283185307179586,radius=10+parity_random()*15;
 int x=(int)floor(p.x+sin(angle)*radius),z=(int)floor(p.z+cos(angle)*radius);
 if(x<=-2046||x>=2046||z<=-2046||z>=2046)return 0;
 double y=parity_ground(x,z)+.01,v=parity_random();
 BPhVec q={x+.5,y,z+.5};int kind=MOB_PIG;
 if(night()&&v<.18){
  kind=MOB_ZOMBIE;
  for(int i=3;i<MOB_LIMIT-4;i++)if(mobs[i].alive&&mobs[i].kind==MOB_ZOMBIE&&mob_distance(q.x,q.y,q.z,mobs+i)<12){kind=MOB_PIG;break;}
 }else if(v<.5)kind=MOB_SHEEP;
 double r,h,hp;modern_mob_size(kind,&r,&h,&hp);
 if(geo_biome(x,z,terr(x,z))==BIO_COAST||bph_box(parity_physics(),q,r,h))return 0;
 for(int i=3;i<MOB_LIMIT-4;i++){
  Creature *m=mobs+i;if(!m->alive)continue;
  double mr,mh,mhp;modern_mob_size(m->kind,&mr,&mh,&mhp);
  if(fabs(q.x-m->x)<r+mr&&fabs(q.z-m->z)<r+mr&&q.y<m->y+mh&&q.y+h>m->y)return 0;
 }
 mobs[slot]=(Creature){.x=q.x,.y=q.y,.z=q.z,.hp=hp,.yaw=angle,.kind=kind,.alive=1};
 return 1;
}
static void modern_animal_step(Creature *m,double dt){
 int zombie=m->kind==MOB_ZOMBIE;
 double player_dist=mob_distance(p.x,p.y,p.z,m),d=player_dist,speed=zombie?1.15:1;
 int target=zombie?modern_zombie_target(m,&d):-1;
 if(player_dist>=18&&target<0)m->far_time+=dt;else m->far_time=0;
 m->turn-=dt;m->cool=fmax(0,m->cool-dt);
 if(m->turn<=0){m->yaw=parity_random()*6.283185307179586;m->turn=2+parity_random()*5;}
 if(zombie){
  m->aggro=fmax(0,m->aggro-dt);
  if(target!=-1){
   const Creature *a=target>=0?mobs+target:NULL;
   m->last_x=a?a->x:p.x;m->last_y=a?a->y:p.y;m->last_z=a?a->z:p.z;m->aggro=4;
  }
  if(m->aggro>0&&m->last_y>0){
   m->yaw=atan2(m->last_x-m->x,m->last_z-m->z);if(d<.9)speed=0;
  }
 }else if(m->aggro>0){
  m->aggro=fmax(0,m->aggro-dt);
  if(player_dist<18){m->yaw=atan2(m->x-p.x,m->z-p.z);speed=2.3;}
 }
 double r,h,hp;modern_mob_size(m->kind,&r,&h,&hp);
 BPhPlayer q={.pos={m->x,m->y,m->z},.vy=m->vy,.ground=m->ground};
 bph_move(parity_physics(),&q,r,h,sin(m->yaw)*speed+m->knock_x,cos(m->yaw)*speed+m->knock_z,dt);
 m->knock_x*=exp(-6*dt);m->knock_z*=exp(-6*dt);
 if(fabs(q.pos.x-p.x)<r+.29&&fabs(q.pos.z-p.z)<r+.29&&q.pos.y<p.y+(p.eye<1.5?1.5:1.8)&&q.pos.y+h>p.y){
  q.pos.x=m->x;q.pos.z=m->z;
 }
 if(hypot(q.pos.x-m->x,q.pos.z-m->z)<speed*dt*.2){
  if(q.ground)q.vy=6;
  m->turn=0;
 }
 m->x=q.pos.x;m->y=q.pos.y;m->z=q.pos.z;m->vy=q.vy;m->ground=q.ground;
 if(m->y<1||m->far_time>25){m->alive=0;return;}
 if(target>=0&&m->cool==0){
  Creature *victim=mobs+target;
  if(hypot(hypot(m->x-victim->x,m->z-victim->z),m->y-victim->y)<1.6&&resident_line(m,victim)){
   victim->hp-=3;m->cool=1.3;
   if(victim->hp<=0){
    ResidentWalk *w=resident_walk+target;
    w->rest=30;w->count=w->next=0;m->aggro=0;
    if(trade_actor==target){p.station=VS_NONE;trade_actor=-1;}
   }
  }
 }
 if(target==-2&&d<1.6&&m->cool==0){
  if(!solo_afk()&&p.time>=player_hit_at&&wildlife_sees((V3){m->x,m->y,m->z},(V3){p.x,p.y,p.z})){
   player_hit_at=p.time+.35;solo_damage_event(3);solo_tell("Зомби ударил",1.25);
   if(p.hp>0){
    double dx=p.x-m->x,dz=p.z-m->z,k=hypot(dx,dz);
    parity_motion.knock=(BPhVec){k<.001?0:dx/k*4.8,0,k<.001?4.8:dz/k*4.8};vy=3.2;
   }
  }
  m->cool=1.3;
 }
}
static void wildlife(double dt){
 if(world_gen==2)resident_modern_sync();
 else if(world_gen&&p.station!=VS_TRADE){
  Place near_site=site_at((int)floor(p.x),(int)floor(p.z));
  if(near_site.valid&&near_site.kind==GEOVILLAGE&&
     (!resident_site.valid||near_site.x!=resident_site.x||near_site.z!=resident_site.z))
   stock_village(near_site);
 }
 int is_modern_tick=world_gen==2&&++modern_frame%3==0;
 if(world_gen!=2)resident_tick(dt);
 else if(is_modern_tick&&!solo_afk()){modern_push_mobs();resident_tick(.05);}
 if(world_gen!=2)maybe_spawn();
 for(int i=3;i<MOB_LIMIT;i++){
  Creature *m=mobs+i;if(!m->alive||guard_bit(m->kind))continue;
  double d=trader_dist(i);
  int hostile=m->kind==MOB_ZOMBIE;
  if(world_gen==2){
   if(is_modern_tick&&!solo_afk())modern_animal_step(m,.05);
   continue;
  }
  if(hostile&&!night()&&p.time>=m->cool){m->hp-=2;m->cool=p.time+1;if(m->hp<=0){m->alive=0;continue;}}
  if(hostile&&d<17)m->yaw=atan2(p.x-m->x,p.z-m->z);
  else if(p.time>=m->turn){m->yaw=erand()*6.2831853;m->turn=p.time+1.2+erand()*3.5;}
  if(hostile&&d<1.38&&p.time>=player_hit_at&&
     open_path(m->x,m->y+1.3,m->z,p.x,p.y+p.eye*.7,p.z)){
   player_hit_at=p.time+1.0;solo_damage_event(2.5);solo_tell("Зомби ударил",1.25);
  }
  double s=(hostile&&d<1.10?0:hostile&&d<17?1.70:.56)*dt;
  double x=m->x+sin(m->yaw)*s,z=m->z+cos(m->yaw)*s;
  int a=(int)floor(x),b=(int)floor(z);
  double y=-1;
  if(a==(int)floor(m->x)&&b==(int)floor(m->z))y=m->y;
  else y=ground_at(a,b,(int)floor(m->y)-1);
  if(y>=0&&fabs(y-m->y)<1.2&&!collision(x,y,z,animal_height(m->kind))){
   m->x=x;m->y=y;m->z=z;
  }else m->turn=p.time-.1;
 }
 if(is_modern_tick){
  modern_compact();
  if(modern_frame%120==0)modern_surface_spawn();
 }
 mob_target=aim_creature(4);
 if(p.station==VS_TRADE&&!trader_valid()){p.station=VS_NONE;trade_actor=-1;}
 if(water_at(p.x,p.y+p.eye,p.z)){
  airless+=dt;
  if(airless>=13&&p.time>player_hit_at){solo_damage_event(1);player_hit_at=p.time+1.2;solo_tell("Нужен воздух",1.4);}
 }else airless=fmax(0,airless-dt*4);
}
static int write_ecosystem(FILE *f){
 if(fprintf(f,"%d %d %u\n",market_built,ncrops,harvest_count)<0)return 0;
 for(int i=0;i<3;i++){
  if(world_gen==2){if(fputs("0 0 0 0\n",f)<0)return 0;}
  else if(fprintf(f,"%d %.17g %.17g %.17g\n",mobs[i].alive,mobs[i].x,mobs[i].y,mobs[i].z)<0)return 0;
 }
 for(int i=0;i<ncrops;i++){
  const Crop *c=crops+i;
  if(fprintf(f,"%d %d %d %d %.17g\n",c->x,c->y,c->z,c->stage,c->grows)<0)return 0;
 }return 1;
}
static int read_ecosystem(FILE *f){
 int version,n;unsigned harvest;
 if(fscanf(f,"%d %d %u",&version,&n,&harvest)!=3||version<0||version>1||n<0||n>FARM_LIMIT)return 0;
 market_built=version;harvest_count=harvest;
 for(int i=0;i<3;i++){
  int alive;double a,b,c;
  if(fscanf(f,"%d %lf %lf %lf",&alive,&a,&b,&c)!=4||alive<0||alive>1||!isfinite(a)||!isfinite(b)||!isfinite(c)||fabs(a)>2048||fabs(c)>2048||b<0||b>65)return 0;
  if(alive)mobs[i]=(Creature){.x=a,.y=b,.z=c,.kind=TRADER_FARM+i,.alive=1,.hp=20};
 }
 for(int i=0;i<n;i++){
  Crop c;
  if(fscanf(f,"%d %d %d %d %lf",&c.x,&c.y,&c.z,&c.stage,&c.grows)!=5||
     c.x < -2048||c.x>2047||c.z < -2048||c.z>2047||c.y<1||c.y>=64||
     c.stage<YWHEAT||c.stage>YPOTATO||!isfinite(c.grows)||c.grows<0||c.grows>1e12||
     crop_index(c.x,c.y,c.z)>=0)return 0;
  if(block(c.x,c.y,c.z)==c.stage)crops[ncrops++]=c;
 }return 1;
}
