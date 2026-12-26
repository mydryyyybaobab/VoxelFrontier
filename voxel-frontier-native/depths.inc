typedef struct {unsigned wins,prize,return_valid;double rx,ry,rz;} DepthRun;
static DepthRun depths;
static double guard_windup[3];
static double guard_wait[3];
static double melt_at;
static NDProgress nd_progress;
static double nd_rest[4],nd_grace,nd_clock;
enum { ND_EMBER=VF_CUE_EMBER,ND_ARROW=VF_CUE_ARROW,ND_SLASH=VF_CUE_SLASH,ND_SLAM=VF_CUE_SLAM };
typedef struct {BPhPlayer motion;BPhVec target;double cool,windup,far_time;int cue;} NDMob;
typedef struct {BPhVec p;double yaw,pitch,speed,left;int cue;} NDShot;
static NDMob nd_ai[4];
static NDShot nd_shots[24];
static int nd_shot_count;
static void spawn(void);
static NDVec nd_pos(void){return (NDVec){p.x,p.y,p.z};}
static int nd_runtime_box(void *ctx,NDVec q,double r,double h){
 (void)ctx;return bph_box(parity_physics(),(BPhVec){q.x,q.y,q.z},r,h);
}
static int nd_runtime_wet(void *ctx,NDVec q){
 (void)ctx;return bph_wet(parity_physics(),(BPhVec){q.x,q.y,q.z});
}
static int nd_runtime_bag(void *ctx,const char *const *ids,int n,int add){
 (void)ctx;VFStack tmp[VF_SLOTS];memcpy(tmp,p.bag,sizeof(tmp));
 for(int j=0;j<n;j++)if(!(add?store(tmp,ids[j],1):consume(tmp,ids[j],1)))return 0;
 memcpy(p.bag,tmp,sizeof(tmp));return 1;
}
static NDVec nd_runtime_spawn(void *ctx){
 (void)ctx;VFState saved=p;spawn();NDVec q=nd_pos();p=saved;return q;
}
static NDEnv nd_runtime(void){
 return (NDEnv){parity_depth_world(),NULL,nd_runtime_box,nd_runtime_wet,nd_runtime_bag,nd_runtime_spawn};
}
static void nd_actor_feedback(int index,VFActor *actor){
 if(world_gen!=2||index<MOB_LIMIT-4||index>=MOB_LIMIT||!guard_bit(mobs[index].kind))return;
 const NDMob *a=&nd_ai[index-(MOB_LIMIT-4)];actor->cue=a->cue;
 if(a->cue==ND_EMBER||a->cue==ND_ARROW){
  actor->has_target=1;actor->target_x=(float)a->target.x;actor->target_y=(float)a->target.y;actor->target_z=(float)a->target.z;
 }
}
static inline void nd_runtime_reset(void){
 nd_progress=(NDProgress){0};nd_grace=nd_clock=0;nd_shot_count=0;
 memset(nd_rest,0,sizeof(nd_rest));memset(nd_ai,0,sizeof(nd_ai));
}
static void nd_runtime_move(NDVec q,double yaw){
 p.x=q.x;p.y=q.y;p.z=q.z;p.eye=1.62;vy=airless=0;grounded=0;
 parity_motion=(BPhPlayer){.pos={q.x,q.y,q.z}};parity_substep=parity_jump_pending=0;
 last.yaw=(float)yaw;last.pitch=0;p.forced_yaw=yaw;p.forced_pitch=0;p.view_seq++;p.station=VS_NONE;station_idx=-1;
 p.target=0;p.progress=0;mining_slot=-1;clear_cast();mob_target=-1;nd_grace=p.time+5;
}
static inline int nd_runtime_repair(void){
 if(world_gen!=2||!in_depths())return 0;
 LDWorld w=parity_depth_world();
 NDVec q=nd_center(nd_progress.discovered?nd_checkpoint(w):nd_entry());
 if(!nd_progress.visited||nd_runtime_box(NULL,q,.29,1.8))q=nd_center(nd_entry());
 if(!nd_progress.visited)q=nd_runtime_spawn(NULL);
 else if(nd_runtime_box(NULL,q,.29,1.8)){
  NDEnv e=nd_runtime();q=nd_return_point(&e,&nd_progress);nd_progress.has_back=0;nd_progress.yaw=0;
 }
 nd_runtime_move(q,last.yaw);return 1;
}
static void nd_runtime_defeat(int kind){
 int i=kind-D_GUARDIAN;Creature *m=mobs+MOB_LIMIT-4+i;
 const char *name=nd_kill(parity_depth_world(),&nd_progress,nd_pos(),(NDVec){m->x,m->y,m->z},i,nd_rest);
 if(name){VFStack item={.count=1};snprintf(item.id,sizeof(item.id),"%s",name);add_drop(item,m->x,m->y+.32,m->z,1.75);}
 if(i==3&&nd_progress.defeated){depths.wins=7;solo_tell("Страж повержен. Забери награду у Алтаря горна",4);}
}
static BPhVec nd_as_ph(NDVec a){return (BPhVec){a.x,a.y,a.z};}
static double nd_distance(BPhVec a,BPhVec b){double x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return sqrt(x*x+y*y+z*z);}
static BPhVec nd_body(void){return (BPhVec){p.x,p.y+(p.eye<1.5?1.5:1.8)*.63,p.z};}
static BPhVec nd_eye(Creature *m,const NDEncounter *s){return (BPhVec){m->x,m->y+s->height*.71,m->z};}
static int nd_visible(BPhVec a,BPhVec b){
 double n=nd_distance(a,b);
 return n<.02||!br_block_ray(parity_physics(),a,(BPhVec){(b.x-a.x)/n,(b.y-a.y)/n,(b.z-a.z)/n},n).id;
}
static int nd_vulnerable(void){return !solo_afk()&&p.time>=nd_grace&&p.time>=player_hit_at&&p.hp>0;}
static void nd_damage(double damage){if(nd_vulnerable()){solo_damage_event(damage);player_hit_at=p.time+.35;}}
static void nd_flight(double dt){
 int keep=0;
 for(int i=0;i<nd_shot_count;i++){
  NDShot s=nd_shots[i];double step=fmin(dt,s.left);
  if(step<=0||!nd_in(parity_depth_world(),(NDVec){s.p.x,s.p.y,s.p.z}))continue;
  double distance=step*s.speed,cp=cos(s.pitch);
  BPhVec ray={sin(s.yaw)*cp,sin(s.pitch),cos(s.yaw)*cp};
  BRHit wall=br_block_ray(parity_physics(),s.p,ray,distance);double t=0;
  if(in_depths()&&nd_vulnerable()&&br_bounds(s.p,ray,(BPhVec){p.x-.32,p.y-.02,p.z-.32},
   (BPhVec){p.x+.32,p.y+(p.eye<1.5?1.5:1.8)+.03,p.z+.32},wall.t,&t,NULL)&&t<wall.t){
   nd_damage(s.cue==ND_EMBER?3:2);continue;
  }
  if(wall.id)continue;
  s.p=bph_shift(s.p,ray.x*distance,ray.y*distance,ray.z*distance);s.left-=step;
  if(s.left>0&&s.p.y>0&&s.p.y<64&&nd_in(parity_depth_world(),(NDVec){s.p.x,s.p.y,s.p.z}))nd_shots[keep++]=s;
 }
 nd_shot_count=keep;
}
static void nd_begin(Creature *m,NDMob *a,int cue,double delay,BPhVec target){
 a->cue=cue;a->windup=delay;a->target=target;
 m->yaw=atan2(target.x-m->x,target.z-m->z);
}
static void nd_finish(Creature *m,NDMob *a,const NDEncounter *s){
 int cue=a->cue;a->cue=0;a->windup=0;
 if(cue==ND_EMBER||cue==ND_ARROW){
  a->cool=cue==ND_EMBER?2.85:2.4;
  if(nd_shot_count>=24)return;
  BPhVec from=nd_eye(m,s);double x=a->target.x-from.x,y=a->target.y-from.y,z=a->target.z-from.z;
  nd_shots[nd_shot_count++]=(NDShot){from,atan2(x,z),atan2(y,hypot(x,z)),cue==ND_EMBER?6.1:10.2,cue==ND_EMBER?2.3:1.45,cue};
  return;
 }
 int slam=cue==ND_SLAM;double x=p.x-m->x,z=p.z-m->z,r=hypot(x,z);
 a->cool=slam?2.15:1.5;
 if(!in_depths()||!nd_vulnerable()||r>(slam?2.65:2.2)||fabs(p.y-m->y)>1.35||
  (r>.04&&(sin(m->yaw)*x+cos(m->yaw)*z)/r<(slam?-.05:cos(.88)))||!nd_visible(nd_eye(m,s),nd_body()))return;
 nd_damage(slam?4:3);
 if(p.hp>0){
  double k=r<.001?0:4.8*.52/r;
  parity_motion.knock.x=x*k;parity_motion.knock.z=r<.001?4.8*.52:z*k;
  vy=fmax(vy,1.9);
 }
}
static int nd_overlap(BPhVec a,double r,double h,BPhVec b,double rr,double hh){
 return fabs(a.x-b.x)<r+rr&&fabs(a.z-b.z)<r+rr&&a.y<b.y+hh&&a.y+h>b.y;
}
static inline void nd_runtime_hit(int kind){
 if(world_gen!=2||kind<D_GUARDIAN||kind>16)return;
 int i=kind-D_GUARDIAN;Creature *m=mobs+MOB_LIMIT-4+i;NDMob *a=&nd_ai[i];
 double x=m->x-p.x,z=m->z-p.z,d=hypot(x,z);
 a->motion.knock=(BPhVec){d<.001?0:x/d*4.8,0,d<.001?4.8:z/d*4.8};a->motion.vy=3.2;
 if(i!=3&&a->cue){a->cue=0;a->windup=0;a->cool=fmax(a->cool,.7);}
}
static void nd_combat_step(double dt){
 LDWorld w=parity_depth_world();int explorer=in_depths()&&!solo_afk();NDVec q=nd_pos();
 if(explorer){
  if(nd_discover(w,&nd_progress,q))solo_tell("Форт горна найден. Алтарь ждёт три печати",4);
  if(p.time>=melt_at&&p.time>=nd_grace&&block((int)floor(q.x),(int)floor(q.y+.18),(int)floor(q.z))==D_MELT){nd_damage(3);melt_at=p.time+.82;}
 }
 for(int i=0;i<4;i++){
  Creature *m=mobs+MOB_LIMIT-4+i;NDMob *a=&nd_ai[i];const NDEncounter *s=nd_encounters+i;
  NDVec anchor={0};double facing=0;if(!nd_spawn_candidate(w,i,0,&anchor,&facing))continue;BPhVec home=nd_as_ph(anchor);
  if(!m->alive)continue;
  BPhVec at={m->x,m->y,m->z},pp=nd_as_ph(q);
  NDEncounter eligible=*s;eligible.activation-=1;
  NDVec pivot=nd_center(nd_checkpoint(w));double ex=q.x-pivot.x,ez=q.z-pivot.z;
  int turn=ld_fort(w).turn;
  double local=4148.5+(turn==0?ex:turn==1?ez:turn==2?-ex:-ez);
  int prey=explorer&&nd_distance(home,pp)<=s->range&&local>=eligible.activation&&
    (i!=3||(nd_progress.visited&&nd_progress.ready&&!nd_progress.defeated));
  a->cool=fmax(0,a->cool-dt);double dx=0,dz=0,speed=0;
  if(!prey){
   a->far_time+=dt;a->cue=0;dx=home.x-at.x;dz=home.z-at.z;speed=hypot(dx,dz)<.3?0:.95;
  }else{
   a->far_time=0;
   if(a->cue){a->windup-=dt;if(a->windup<=0)nd_finish(m,a,s);}
   else{
    dx=q.x-at.x;dz=q.z-at.z;double d=nd_distance(at,pp);BPhVec body=nd_body();
    int visible=fabs(q.y-at.y)<5&&nd_visible(nd_eye(m,s),body);
    m->yaw=atan2(dx,dz);
    if(i==0){if(a->cool==0&&visible&&d<=13)nd_begin(m,a,ND_EMBER,.95,body);}
    else if(i==1){
     if(a->cool==0&&visible&&d<=12)nd_begin(m,a,ND_ARROW,.72,body);
     else if(d<3.2&&visible){dx=-dx;dz=-dz;speed=.95;}
     else if(d>5.3||!visible)speed=1.25;
    }else{
     speed=d<1.35?0:i==3?1.46:2.05;
     if(a->cool==0&&visible&&fabs(q.y-at.y)<1.35){
      if(i==2&&d<=2.05){nd_begin(m,a,ND_SLASH,.54,body);speed=0;}
      else if(i==3&&d<=2.6){nd_begin(m,a,ND_SLAM,1.08,body);speed=0;}
      else if(i==3&&d>=4.1&&d<=12.5){nd_begin(m,a,ND_EMBER,1.04,body);speed=0;}
     }
    }
   }
  }
  if(hypot(at.x-home.x,at.z-home.z)>s->leash){a->cue=0;dx=home.x-at.x;dz=home.z-at.z;speed=1.3;}
  double n=hypot(dx,dz);if(n>.02){dx=dx/n*speed;dz=dz/n*speed;}else dx=dz=0;
  a->motion.pos=at;bph_move(parity_physics(),&a->motion,s->radius,s->height,dx+a->motion.knock.x,dz+a->motion.knock.z,dt);
  double decay=exp(-6*dt);a->motion.knock.x*=decay;a->motion.knock.z*=decay;
  BPhVec next=a->motion.pos;
  if(explorer&&nd_overlap(next,s->radius,s->height,pp,.29,p.eye<1.5?1.5:1.8)){next.x=at.x;next.z=at.z;}
  if(speed>0&&a->motion.ground&&hypot(next.x-at.x,next.z-at.z)<speed*dt*.2)a->motion.vy=5.8;
  m->x=next.x;m->y=next.y;m->z=next.z;
  if(!nd_in(w,(NDVec){next.x,next.y,next.z})||next.y<1||a->far_time>25)m->alive=0;
 }
 nd_flight(dt);
 for(int i=0;i<4;i++){
  nd_rest[i]=fmax(0,nd_rest[i]-dt);
  Creature *m=mobs+MOB_LIMIT-4+i;const NDEncounter *s=nd_encounters+i;
  if(!explorer||m->alive||nd_rest[i]>0||!nd_can_wake(w,&nd_progress,q,i))continue;
  for(int j=0;j<7;j++){
   NDVec at={0};double yaw=0;if(!nd_spawn_candidate(w,i,j,&at,&yaw))continue;
   if(!nd_in(w,at)||!bph_solid(block((int)floor(at.x),(int)floor(at.y)-1,(int)floor(at.z)))||
      nd_runtime_box(NULL,at,s->radius,s->height)||(hypot(at.x-q.x,at.z-q.z)<1.65&&fabs(at.y-q.y)<3))continue;
   int busy=0;
   for(int k=0;k<4;k++){
    const Creature *other=mobs+MOB_LIMIT-4+k;const NDEncounter *u=nd_encounters+k;
    if(other->alive&&nd_overlap(nd_as_ph(at),s->radius,s->height,(BPhVec){other->x,other->y,other->z},u->radius,u->height)){busy=1;break;}
   }
   if(busy)continue;
   *m=(Creature){.x=at.x,.y=at.y,.z=at.z,.hp=s->hp,.yaw=yaw,.kind=D_GUARDIAN+i,.alive=1};
   nd_ai[i]=(NDMob){.motion={.ground=1},.cool=.75+.35*i};break;
  }
 }
}
static void nd_runtime_tick(double dt){
 nd_clock+=dt;
 while(nd_clock+1e-9>=.05){nd_clock-=.05;nd_combat_step(.05);}
}
static void guard_defeated(int kind){if(world_gen==2){nd_runtime_defeat(kind);return;}depths.wins|=(unsigned)guard_bit(kind);solo_tell(depths.wins==7?"Бастион пройден. Подойди к алтарю.":"Защитник повержен",3);}
static void guard_spawn(void){
 memset(guard_windup,0,sizeof(guard_windup));memset(guard_wait,0,sizeof(guard_wait));
 for(int j=3;j<MOB_LIMIT;j++)mobs[j].alive=0;
 if(world_gen==2||!in_depths())return;
 for(int i=0;i<3;i++){
  static const int mz[]={29,37,44};
  static const double hp[]={15,23,33};
  int kind=D_GUARDIAN+i;if(depths.wins&(unsigned)guard_bit(kind))continue;
  mobs[MOB_LIMIT-3+i]=(Creature){.x=DEPTH_X+.5,.y=20.001,.z=mz[i]+.5,.kind=kind,
   .hp=hp[i],.alive=1,.turn=p.time};
 }
}
static void start_depths(void){
 depths.return_valid=1;depths.rx=p.x;depths.ry=p.y;depths.rz=p.z;
 p.x=DEPTH_X+.5;p.y=20.001;p.z=.5;vy=0;airless=0;
 p.station=VS_NONE;station_idx=-1;clear_cast();mob_target=-1;
 guard_spawn();solo_tell("Тлеющие глубины: пройди Бастион Горна",4);
}
static void leave_depths(void){
 if(world_gen==2){
  NDEnv e=nd_runtime();NDVec q=nd_pos();double yaw=last.yaw;
  if(nd_leave(&e,&nd_progress,&q,&yaw)==ND_RETURNED){nd_runtime_move(q,yaw);guard_spawn();solo_tell("Возвращение на поверхность",3);}
  return;
 }
 p.x=depths.return_valid?depths.rx:.5;p.y=depths.return_valid?depths.ry:terr(0,0)+1.001;
 p.z=depths.return_valid?depths.rz:.5;
 vy=0;airless=0;p.station=VS_NONE;station_idx=-1;clear_cast();mob_target=-1;
 guard_spawn();solo_tell("Ты вернулся на поверхность",3);
}
static int depths_use(int b,char *msg){
 if(world_gen==2){
  NDEnv e=nd_runtime();NDVec q=nd_pos();BTPos target={hit.x,hit.y,hit.z};
  double yaw=last.yaw;int result=b==D_GATE?nd_gate_use(&e,&nd_progress,target,&q,&yaw):nd_altar_use(&e,&nd_progress,q,target);
  switch(result){
   case ND_ARRIVED:case ND_RETURNED:nd_runtime_move(q,yaw);guard_spawn();
    solo_tell(result==ND_RETURNED?"Возвращение на поверхность":"Тлеющие глубины: ищи Форт горна",4);break;
   case ND_READY:solo_tell("Алтарь пробудил Стража горна",4);break;
   case ND_REWARD:depths.prize=1;solo_tell("Клинок Бездны получен. Испытание пройдено!",4);break;
   case ND_FINISHED:solo_tell("Летопись: Страж горна повержен",3);break;
   case ND_FIGHT:solo_tell("Страж горна призван. Победи его у алтаря",4);break;
   case ND_SEALS:return reply(msg,"Алтарь ждёт жаровое ядро, костяной осколок и базальтовую печать");
   case ND_FULL:return reply(msg,"Освободи место в рюкзаке для Клинка Бездны");
   default:return reply(msg,"Разлом или алтарь недоступен");
  }
  return reply(msg,NULL);
 }
 if(b==D_GATE){
  if(in_depths())leave_depths();else start_depths();
  return reply(msg,NULL);
 }
 if(b==D_ALTAR&&in_depths()){
  if(depths.wins!=7)return reply(msg,"Алтарь закрыт. Победи трёх защитников бастиона.");
  if(depths.prize)return reply(msg,"Награда уже забрана");
  if(!loot_item("depths_blade",1))return reply(msg,"Освободи место для Клинка Бездны");
  depths.prize=1;solo_tell("Получен Клинок Бездны. Назад через Камень разлома.",4);
  return reply(msg,NULL);
 }
 return reply(msg,"Неизвестный объект");
}
static void depths_tick(double dt){
 if(world_gen==2){nd_runtime_tick(dt);return;}
 if(!in_depths())return;
 if(block((int)floor(p.x),(int)floor(p.y+.13),(int)floor(p.z))==D_MELT&&p.time>=melt_at){
  solo_damage_event(3);melt_at=p.time+.80;solo_tell("Расплав обжигает",1.35);
 }
 for(int j=0;j<3;j++){
  Creature *m=&mobs[MOB_LIMIT-3+j];if(!m->alive)continue;
  double x=p.x-m->x,z=p.z-m->z,d=hypot(x,z);
  if(d>18||fabs(p.y-m->y)>5)continue;
  static const double reach[]={6.4,1.65,2.9};
  static const double damage[]={2.3,3.1,4.2};
  static const double delay[]={.82,.55,1.18};
  int visible=open_path(m->x,m->y+1.3,m->z,p.x,p.y+p.eye*.70,p.z);
  if(guard_windup[j]){
   if(p.time>=guard_windup[j]){
    guard_windup[j]=0;guard_wait[j]=p.time+1.05+j*.22;
    if(d<reach[j]&&visible&&p.time>player_hit_at){
     solo_damage_event(damage[j]);player_hit_at=p.time+.45;
     solo_tell(j==0?"Обжёг огненный залп":j==1?"Рыцарь ударил":"Волна стража задела тебя",1.55);
    }
   }
   continue;
  }
  if(visible&&d<reach[j]&&p.time>=guard_wait[j]){
   guard_windup[j]=p.time+delay[j];solo_tell(j==0?"Дозорный готовит залп: уйди за колонну":j==1?"Рыцарь замахнулся: отойди":"Страж готовит волну: отступи",1.28);
   continue;
  }
  if(d<1.2||(j==0&&d<3.7))continue;
  double move=dt*(j==1?1.85:j==0?1.15:1.37);
  double nx=m->x+move*x/d,nz=m->z+move*z/d;
  if(nz<24.6||nz>50||fabs(nx-DEPTH_X)>9)continue;
  if(!collision(nx,m->y,nz,1.70)){m->x=nx;m->z=nz;}
  else if(!collision(nx,m->y,m->z,1.70))m->x=nx;
  else if(!collision(m->x,m->y,nz,1.70))m->z=nz;
 }
}
static int write_depths(FILE *f){
 if(world_gen==2){NDProgress *d=&nd_progress;
  return fprintf(f,"%d %d %d %d %d %d %.17g %.17g %.17g %.17g\n",d->visited,d->has_back,d->ready,d->defeated,d->reward,d->discovered,d->back.x,d->back.y,d->back.z,d->yaw)>=0;
 }
 return fprintf(f,"%u %u %u %.17g %.17g %.17g\n",depths.wins,depths.prize,depths.return_valid,depths.rx,depths.ry,depths.rz)>=0;
}
static int read_depths(FILE *f){
 if(world_gen==2){
  NDProgress *d=&nd_progress;
  if(fscanf(f,"%d %d %d %d %d %d %lf %lf %lf %lf",&d->visited,&d->has_back,&d->ready,&d->defeated,&d->reward,&d->discovered,&d->back.x,&d->back.y,&d->back.z,&d->yaw)!=10)return 0;
  int flags[]={d->visited,d->has_back,d->ready,d->defeated,d->reward,d->discovered};
  for(unsigned i=0;i<sizeof(flags)/sizeof(*flags);i++)if(flags[i]<0||flags[i]>1)return 0;
  if(!isfinite(d->back.x)||fabs(d->back.x)>=2048||!isfinite(d->back.z)||fabs(d->back.z)>=2048||!isfinite(d->back.y)||d->back.y<0||d->back.y>71||!isfinite(d->yaw)||
     (d->reward&&!d->defeated)||(d->defeated&&!d->ready)||(!d->visited&&(d->has_back||d->ready||d->discovered)))return 0;
  depths.wins=d->defeated?7:0;depths.prize=(unsigned)d->reward;return 1;
 }
 if(fscanf(f,"%u %u %u %lf %lf %lf",&depths.wins,&depths.prize,&depths.return_valid,&depths.rx,&depths.ry,&depths.rz)!=6||
    depths.wins>7||depths.prize>1||depths.return_valid>1||!isfinite(depths.rx)||!isfinite(depths.ry)||!isfinite(depths.rz)||
    fabs(depths.rx)>2047||fabs(depths.rz)>2047||depths.ry<0||depths.ry>66||(depths.prize&&depths.wins!=7))return 0;
 return 1;
}
