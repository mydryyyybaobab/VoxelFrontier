/* Offline solo commands only. This parser never accesses files or the network. */
static int vc_decimal(const char *s,double *value){
 const char *q=s;
 if(*q=='+'||*q=='-')q++;
 int digits=0;
 while(*q>='0'&&*q<='9'){q++;digits++;}
 if(*q=='.'){q++;while(*q>='0'&&*q<='9'){q++;digits++;}}
 if(!digits)return 0;
 if(*q=='e'||*q=='E'){
  q++;if(*q=='+'||*q=='-')q++;
  const char *a=q;while(*q>='0'&&*q<='9')q++;if(q==a)return 0;
 }
 if(*q)return 0;
 char *end;errno=0;double v=strtod(s,&end);
 if(errno==ERANGE||end!=q||!isfinite(v))return 0;
 *value=v;return 1;
}
static int vc_coord(const char *a,double base,double *out){
 double value=0;
 if(*a=='~'){if(a[1]&&!vc_decimal(a+1,&value))return 0;value+=base;}
 else if(!vc_decimal(a,&value))return 0;
 if(!isfinite(value))return 0;
 *out=value;return 1;
}
static int vc_pos(char *const *a,BPhVec *q,char *msg){
 if(!vc_coord(a[0],p.x,&q->x)||!vc_coord(a[1],p.y,&q->y)||!vc_coord(a[2],p.z,&q->z))
  return reply(msg,"Неверная координата");
 if(q->x< -2048||q->x>=2048||q->z< -2048||q->z>=2048||q->y<1||q->y>=62)
  return reply(msg,"За границей мира");
 return 1;
}
static int vc_amount(const char *s){
 if(*s=='+')s++;
 int n=0;if(!*s)return 0;
 for(;*s;s++){if(*s<'0'||*s>'9')return 0;n=n*10+(*s-'0');if(n>64)return 0;}
 return n;
}
static int vc_block(const char *name){
 if(!strcmp(name,"air"))return AIR;
 if(!strcmp(name,"door"))return DOOR_X;
 static const struct {const char *id;int b;} rest[]={
  {"wheat_crop",30},{"empty_chest",32},{"carrot_crop",33},{"potato_crop",34},
  {"young_wheat",35},{"young_carrot",36},{"young_potato",37},{"depths_stone",56},
  {"depths_brick",57},{"depths_melt",59},{"depths_gate",60},{"depths_altar",61},
  {"depths_cinder",62},{"depths_bark",63},{"depths_lock",64},{"mossy_stone",65},
  {"mossy_brick",66},{"vine",67}
 };
 for(size_t i=0;i<sizeof(rest)/sizeof(*rest);i++)if(!strcmp(rest[i].id,name))return rest[i].b;
 for(int i=1;i<80;i++)if(ids[i]&&!strcmp(ids[i],name))return i;
 for(int i=0;i<6;i++){
  if(!strcmp(slab_id[i],name))return shape_code(i,0);
  if(!strcmp(stairs_id[i],name))return shape_code(i,3);
 }
 return -1;
}
static int vc_locate(const char *kind,char *msg){
 int type=!strcmp(kind,"village")?GEOVILLAGE:!strcmp(kind,"station")?GEOOBS:!strcmp(kind,"camp")?NL_CAMP:0;
 if(!type)return reply(msg,"/locate village|camp|station");
 int px=(int)floor(p.x),pz=(int)floor(p.z);
 double best=INFINITY;Place found={0};BTPos arrival={0};
 if(world_gen==2){
  SVWorld v=parity_world.villages;SCCampWorld c=sv_camp_world(&parity_world.villages);LSWorld s=bp_stations(&parity_world);
  int size=type==GEOVILLAGE?sv_grid(v.gen):type==GEOOBS?LS_GRID:SC_CELL;
  int cx=btr_div(px,size),cz=btr_div(pz,size),r=type==GEOOBS?6:8;
  for(int z=cz-r;z<=cz+r;z++)for(int x=cx-r;x<=cx+r;x++){
   Place site={0};BTPos q={0};
   if(type==GEOVILLAGE){SVVillage a;if(sv_village_at(v,x,z,&a))site=nl_village(a);}
   else if(type==NL_CAMP){SCCamp a;if(sc_camp_at(c,x,z,&a))site=nl_camp(&parity_world,a);}
   else {LSStation a;if(ls_station_at(&s,x,z,&a)){site=nl_station(&parity_world,a);q=ls_entrance(a);}}
   if(site.valid){
    double d=nl_hypot(site.x-p.x,site.z-p.z);
    if(d<best){best=d;found=site;arrival=q;}
   }
  }
  if(type==GEOVILLAGE)for(size_t i=0;i<v.legacy_count;i++){
   Place a=nl_village(v.legacy[i]);double d=nl_hypot(a.x-p.x,a.z-p.z);
   if(d<best){best=d;found=a;}
  }
 }else if(world_gen)found=nearest_site(px,pz,type);
 if(!found.valid)return reply(msg,type==GEOVILLAGE?"Деревня поблизости не найдена":type==NL_CAMP?"Лагерь поблизости не найден":"Обсерватория поблизости не найдена");
 if(type==GEOOBS&&world_gen==2){found.x=arrival.x;found.y=arrival.y-1;found.z=arrival.z;}
 if(msg){
  static const char *const biomes[]={"","meadow","forest","desert","acacia","birch","cherry","snow","ocean"};
  if(type==GEOVILLAGE)snprintf(msg,VF_TEXT,"Деревня: %d %d %d (%s)",found.x,found.y+1,found.z,biomes[found.biome>=1&&found.biome<=8?found.biome:0]);
  else snprintf(msg,VF_TEXT,"%s: %d %d %d",type==GEOOBS?"Заброшенная обсерватория":"Лагерь",found.x,found.y+1,found.z);
 }
 return 1;
}
static void vc_time(double t){
 double d=t-p.time;
 if(cast.active)cast.at+=d;
 for(int i=0;i<ncrops;i++)crops[i].grows=fmax(0,crops[i].grows+d);
 for(int i=drop_count-1;i>=0;i--){
  if(p.time-drops[i].born>300){--drop_count;memmove(drops+i,drops+i+1,(size_t)(drop_count-i)*sizeof(*drops));}
  else drops[i].born+=d;
 }
 double *timers[]={&notice_until,&bandage_at,&player_hit_at,&player_attack_at,&melt_at,&next_spawn,&next_farm,&nd_grace};
 for(size_t i=0;i<sizeof(timers)/sizeof(*timers);i++)*timers[i]=fmax(0,*timers[i]+d);
 if(world_gen!=2){
  for(int i=0;i<MOB_LIMIT;i++){mobs[i].turn=fmax(0,mobs[i].turn+d);mobs[i].cool=fmax(0,mobs[i].cool+d);}
  for(int i=0;i<3;i++){
   if(guard_windup[i]>0)guard_windup[i]=fmax(.000001,guard_windup[i]+d);
   guard_wait[i]=fmax(0,guard_wait[i]+d);resident_walk[i].wait=fmax(0,resident_walk[i].wait+d);
  }
 }
 p.time=t;
}
int vf_command(const char *line,char *msg){
 if(!on)return reply(msg,"Открой одиночный мир");
 if(!line)return reply(msg,"Пустая команда");
 char copy[257];size_t i=0;
 for(;i<sizeof(copy)-1&&line[i];i++){
  unsigned char c=(unsigned char)line[i];if(c<32||c==127)return reply(msg,"Недопустимый символ");
  copy[i]=(char)c;
 }
 if(line[i])return reply(msg,"Команда слишком длинная");
 copy[i]=0;
 char *a[7],*q=copy;int n=0;
 while(*q==' ')q++;
 if(*q++!='/')return reply(msg,"Команда должна начинаться с /");
 while(*q){
  while(*q==' ')q++;
  if(!*q)break;
  if(n==7)return reply(msg,"Слишком много аргументов");
  a[n++]=q;while(*q&&*q!=' ')q++;
  if(*q)*q++=0;
 }
 if(!n)return reply(msg,"Пустая команда");
 idle_ticks=0;
 if(!strcmp(a[0],"help")&&n==1){
  if(msg)snprintf(msg,VF_TEXT,"%s","/seed, /time day|night|0..599, /tp X Y Z, /give предмет [число], /setblock X Y Z блок, /summon pig|sheep|zombie, /clear mobs, /locate village|camp|station, /depths return");
  return 1;
 }
 if(!strcmp(a[0],"seed")){
  if(n!=1)return reply(msg,"Использование: /seed");
  if(msg)snprintf(msg,VF_TEXT,"Сид мира: %u",p.seed);
  return 1;
 }
 if(!strcmp(a[0],"locate"))return n==2?vc_locate(a[1],msg):reply(msg,"/locate village|camp|station");
 if(!strcmp(a[0],"time")){
  double t;
  if(n!=2)return reply(msg,"/time day|night|число");
  if(!strcmp(a[1],"day"))t=90;
  else if(!strcmp(a[1],"night"))t=420;
  else if(!vc_decimal(a[1],&t)||t<0||t>=600)return reply(msg,"Время от 0 до 599");
  vc_time(t);if(msg)snprintf(msg,VF_TEXT,"Время изменено");return 1;
 }
 if(!strcmp(a[0],"tp")){
  BPhVec at;
  if(n!=4)return reply(msg,"Нужны X Y Z");
  if(!vc_pos(a+1,&at,msg))return 0;
  if(world_gen==2?bph_box(parity_physics(),at,.29,p.eye<1.5?1.5:1.8):collision(at.x,at.y,at.z,p.eye+.18))
   return reply(msg,"Место занято");
  p.x=at.x;p.y=at.y;p.z=at.z;vy=0;grounded=0;parity_motion=(BPhPlayer){.pos=at,.crouch=p.eye<1.5};
  parity_jump_pending=0;p.progress=0;mining_slot=-1;
  if(msg)snprintf(msg,VF_TEXT,"Телепортация выполнена");
  return 1;
 }
 if(!strcmp(a[0],"give")){
  if(n<2||n>3)return reply(msg,"/give предмет [число]");
  int count=n==2?1:vc_amount(a[2]);
  if(!count)return reply(msg,"Количество от 1 до 64");
  if(!known_item(a[1])||!loot_item(a[1],count))return reply(msg,"Неизвестный предмет или нет места");
  if(msg)snprintf(msg,VF_TEXT,"Предмет выдан");
  return 1;
 }
 if(!strcmp(a[0],"setblock")){
  BPhVec at;
  if(n!=5)return reply(msg,"/setblock X Y Z блок");
  if(!vc_pos(a+1,&at,msg))return 0;
  int b=vc_block(a[4]),x=(int)floor(at.x),y=(int)floor(at.y),z=(int)floor(at.z);
  if(b<0)return reply(msg,"Неизвестный блок");
  if(is_door(b))return reply(msg,"Дверь ставится как предмет: /give door");
  int old=block(x,y,z);
  if(b==KILN||old==KILN)return reply(msg,"Печь меняется обычным способом");
  int c=find_container(x,y,z);
  if(old==CHEST&&old!=b&&((c>=0&&container_nonempty(containers+c))||
     (c<0&&world_gen==2&&nl_chest(&parity_world,x,y,z))))return reply(msg,"Сначала забери содержимое");
  if((bph_solid(b)||is_shape(b))&&fabs(p.x-x-.5)<.79&&fabs(p.z-z-.5)<.79&&p.y<y+1&&p.y+(p.eye<1.5?1.5:1.8)>y)
   return reply(msg,"Мешает игрок");
  if(!put(x,y,z,b))return reply(msg,"Нельзя изменить блок");
  if(c>=0&&old!=b)remove_container(c);
  if(msg)snprintf(msg,VF_TEXT,"Блок изменён");
  return 1;
 }
 if(!strcmp(a[0],"summon")){
  int k=n!=2?0:!strcmp(a[1],"pig")?MOB_PIG:!strcmp(a[1],"sheep")?MOB_SHEEP:!strcmp(a[1],"zombie")?MOB_ZOMBIE:0;
  if(!k)return reply(msg,"/summon pig|sheep|zombie");
  int index=3;while(index<MOB_LIMIT-4&&mobs[index].alive)index++;
  if(index==MOB_LIMIT-4)return reply(msg,"Лимит мобов");
  BPhVec at={p.x+2,p.y,p.z};double r,h,hp;modern_mob_size(k,&r,&h,&hp);
  if(!world_coord((int)floor(at.x),(int)floor(at.z))||
     (world_gen==2?bph_box(parity_physics(),at,r,h):collision(at.x,at.y,at.z,h)))return reply(msg,"Место занято");
  mobs[index]=(Creature){.x=at.x,.y=at.y,.z=at.z,.hp=hp,.kind=k,.alive=1};
  if(msg)snprintf(msg,VF_TEXT,"Моб создан");
  return 1;
 }
 if(!strcmp(a[0],"clear")){
  if(n!=2||strcmp(a[1],"mobs"))return reply(msg,"/clear mobs");
  for(int j=3;j<MOB_LIMIT;j++)mobs[j].alive=0;
  if(mob_target>=3)mob_target=-1;
  if(msg)snprintf(msg,VF_TEXT,"Мобы удалены");
  return 1;
 }
 if(!strcmp(a[0],"depths")&&n==2&&!strcmp(a[1],"return")){
  if(!in_depths())return reply(msg,"Ты и так на поверхности");
  leave_depths();if(msg)snprintf(msg,VF_TEXT,"Возвращение на поверхность");
  return 1;
 }
 return reply(msg,"Неизвестная команда. /help");
}
