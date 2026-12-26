/* Included by the C world engine; no platform calls. */
#define VF_CONTAINERS 256
typedef struct {int x,y,z,b; double fuel,progress; VFStack bag[27];} Container;
static Container containers[VF_CONTAINERS];
static int container_count,station_idx=-1;
static struct {int active,x,y,z,deep,slot;double bx,by,bz,at;} cast;
static void solo_tell(const char *s,double t){snprintf(p.notice,sizeof(p.notice),"%s",s);notice_until=p.time+t;}
static int food_points(const char *s){
 if(!strcmp(s,"cooked_fish"))return 7;
 if(!strcmp(s,"cooked_meat")||!strcmp(s,"bread"))return 6;
 if(!strcmp(s,"raw_meat")||!strcmp(s,"carrot")||!strcmp(s,"potato"))return 2;
 if(!strcmp(s,"baked_potato"))return 5;
 if(!strcmp(s,"raw_fish"))return 3;
 return !strcmp(s,"apple")?4:0;
}
static int wood_log(const char *s){return !strcmp(s,"log")||!strcmp(s,"spruce_log")||!strcmp(s,"birch_log")||!strcmp(s,"acacia_log")||!strcmp(s,"cherry_log");}
static const char *cook_result(const char *s){
 if(wood_log(s))return "coal";
 static const char *tbl[][2]={{"raw_fish","cooked_fish"},{"raw_meat","cooked_meat"},{"potato","baked_potato"},{"iron_ore","iron_ingot"},{"copper_ore","copper_ingot"},{"gold_ore","gold_ingot"},{"sand","glass"},{"log","coal"},{"cobble","stone"}};
 for(size_t i=0;i<sizeof(tbl)/sizeof(*tbl);i++)if(!strcmp(tbl[i][0],s))return tbl[i][1];
 return NULL;
}
static double burn(const char *s){return !strcmp(s,"coal")?32:wood_log(s)?12:strstr(s,"planks")?5:!strcmp(s,"stick")?2:0;}
static int known_item(const char *s){
 if(world_gen==2&&(!strcmp(s,"ember_core")||!strcmp(s,"bone_shard")||!strcmp(s,"basalt_seal")||!strcmp(s,"warden_heart")))return 1;
 return !strcmp(s,"survey_compass")||!strcmp(s,"bucket")||!strcmp(s,"water_bucket")||block_from_item(s)||item_life(s)||food_points(s)||!strcmp(s,"plant_fiber")||!strcmp(s,"emerald")||!strcmp(s,"wheat")||!strcmp(s,"wheat_seeds")||!strcmp(s,"bandage")||!strcmp(s,"wool")||
 !strcmp(s,"diamond")||!strcmp(s,"iron_ingot")||!strcmp(s,"gold_ingot")||!strcmp(s,"copper_ingot")||burn(s)>0;
}
static int read_stack(FILE *f,VFStack *s){
 char id[48];int q,d;
 if(fscanf(f,"%47s %d %d",id,&q,&d)!=3||q<0||q>64||d<0||d>1250)return 0;
 if(q){
  if(!known_item(id)||q>stack_limit(id)||(item_life(id)&&(q!=1||d<=0||d>old_item_life(id)))||(!item_life(id)&&d))return 0;
  snprintf(s->id,sizeof(s->id),"%s",id);s->count=q;s->durability=d;
 }return 1;
}
static int find_container(int x,int y,int z){
 for(int j=0;j<container_count;j++)if(containers[j].x==x&&containers[j].y==y&&containers[j].z==z)return j;
 return -1;
}
static int ensure_container(int x,int y,int z,int b){
 int n=find_container(x,y,z);if(n>=0)return containers[n].b==b?n:-1;
 if(container_count>=VF_CONTAINERS)return -1;
 Container *c=&containers[container_count];memset(c,0,sizeof(*c));c->x=x;c->y=y;c->z=z;c->b=b;
 if(on&&world_gen==2&&b==CHEST&&!edited_block(x,y,z))nl_generated_chest(&parity_world,x,y,z,c->bag);
 return container_count++;
}
static int container_nonempty(const Container *c){
 for(int q=0;q<(c->b==CHEST?27:3);q++)if(c->bag[q].count)return 1;
 return 0;
}
static void remove_container(int i){
 if(station_idx==i){station_idx=-1;p.station=VS_NONE;}
 else if(station_idx==container_count-1)station_idx=i;
 containers[i]=containers[--container_count];
}
static const int cardinal[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
static int chest_adjacent(int x,int y,int z,int *ox,int *oz){
 int n=0;
 for(int k=0;k<4;k++){
  int ax=x+cardinal[k][0],az=z+cardinal[k][1];
  if(block(ax,y,az)==CHEST){*ox=ax;*oz=az;n++;}
 }
 return n;
}
static int allow_chest(int x,int y,int z){
 if(world_gen==2)return 1;
 int a=0,b=0;
 int n=chest_adjacent(x,y,z,&a,&b);
 if(n==0)return 1;
 if(n>1)return 0;
 int unused_x,unused_z;
 return chest_adjacent(a,y,b,&unused_x,&unused_z)==0;
}
static int pair_for(const Container *c,int *x,int *z){
 if(world_gen==2)return 0;
 if(chest_adjacent(c->x,c->y,c->z,x,z)!=1)return 0;
 int a,b;return chest_adjacent(*x,c->y,*z,&a,&b)==1&&a==c->x&&b==c->z;
}
static int open_container(int x,int y,int z,int b,char *msg){
 int index=ensure_container(x,y,z,b);if(index<0)return reply(msg,"Слишком много ёмкостей");
 if(b==CHEST){
  int px,pz;
  if(pair_for(&containers[index],&px,&pz)&&ensure_container(px,y,pz,b)<0)return reply(msg,"Слишком много ёмкостей");
 }
 station_idx=index;p.station=b==CHEST?VS_CHEST:VS_KILN;p.workbench=0;return reply(msg,NULL);
}
static int valid_container(void){
 if(station_idx<0||station_idx>=container_count)return 0;
 Container *c=&containers[station_idx];
 double x=p.x-(c->x+.5),y=p.y-(c->y+.5),z=p.z-(c->z+.5);
 return x*x+y*y+z*z<=(world_gen==2?20.25:25)&&block(c->x,c->y,c->z)==c->b;
}
static int chest_parts(int *first,int *second){
 *first=station_idx;*second=-1;
 if(!valid_container()||containers[station_idx].b!=CHEST)return 0;
 Container *c=&containers[station_idx];int x,z;
 if(!pair_for(c,&x,&z))return 27;
 int b=find_container(x,c->y,z);if(b<0)return 27;
 if(x<c->x||(x==c->x&&z<c->z)){*first=b;*second=station_idx;}else *second=b;
 return 54;
}
static VFStack *chest_at(int i){
 int a,b,n=chest_parts(&a,&b);if(i<0||i>=n)return NULL;
 return i<27?&containers[a].bag[i]:&containers[b].bag[i-27];
}
static void station_snapshot(VFState *out){
 out->storage_count=0;out->open_chest_count=out->heat_count=0;
 for(int i=0;i<container_count&&out->heat_count<VF_SCENE_PROPS;i++){
  const Container *c=&containers[i];double x=c->x+.5-p.x,y=c->y+.5-p.y,z=c->z+.5-p.z;
  if(c->b==KILN&&c->fuel>0&&x*x+y*y+z*z<400)out->heat_sources[out->heat_count++]=(VFScenePos){c->x,c->y,c->z};
 }
 if(out->station==VS_CHEST){
  int a,b,n=chest_parts(&a,&b);out->storage_count=n;
  if(n){const Container *c=&containers[station_idx];out->open_chests[out->open_chest_count++]=(VFScenePos){c->x,c->y,c->z};}
  if(n)memcpy(out->storage,containers[a].bag,27*sizeof(VFStack));
  if(n==54)memcpy(out->storage+27,containers[b].bag,27*sizeof(VFStack));
 }else if(out->station==VS_KILN&&valid_container()){
  Container *c=&containers[station_idx];out->storage_count=3;memcpy(out->storage,c->bag,3*sizeof(VFStack));
  out->kiln_burn=c->fuel;out->kiln_progress=c->progress;
 }
}
static int move_stack(VFStack *a,VFStack *b,int quantity,char *m){
 if(!a||!b||!a->count)return reply(m,"Пустая ячейка");
 if(a==b)return reply(m,NULL);
 if(quantity==2&&a->count<2)return reply(m,"В стопке только один предмет");
 int limit=stack_limit(a->id);
 if(!quantity&&b->count&&(strcmp(a->id,b->id)||limit==1)){VFStack t=*a;*a=*b;*b=t;return reply(m,NULL);}
 if(b->count&&(strcmp(a->id,b->id)||limit==1))return reply(m,"Выбери пустую ячейку");
 int n=quantity==1?1:quantity==2?(a->count+1)/2:a->count;
 if(n>limit-b->count){if(quantity)return reply(m,"Стопка заполнена");n=limit-b->count;}
 if(!n)return reply(m,"Стопка заполнена");
 if(!b->count){*b=*a;b->count=0;}b->count+=n;pop(a,n);return reply(m,NULL);
}
static int station_action(int kind,int from,int to,char *msg){
 if(!valid_container())return reply(msg,"Подойди ближе");
 if(p.station==VS_CHEST){
  int qty=kind==VA_CHEST_ONE||kind==VA_TAKE_ONE?1:kind==VA_CHEST_HALF||kind==VA_TAKE_HALF?2:0;
  if(kind==VA_CHEST_PUT||kind==VA_CHEST_ONE||kind==VA_CHEST_HALF)
   return move_stack(from>=0&&from<VF_SLOTS?&p.bag[from]:NULL,chest_at(to),qty,msg);
  if(kind==VA_CHEST_TAKE||kind==VA_TAKE_ONE||kind==VA_TAKE_HALF)
   return move_stack(chest_at(from),to>=0&&to<VF_SLOTS?&p.bag[to]:NULL,qty,msg);
  if(kind==VA_CHEST_MOVE||kind==VA_CHEST_MOVE_ONE||kind==VA_CHEST_MOVE_HALF)
   return move_stack(chest_at(from),chest_at(to),kind==VA_CHEST_MOVE_ONE?1:kind==VA_CHEST_MOVE_HALF?2:0,msg);
 }else if(p.station==VS_KILN){
  Container *c=&containers[station_idx];
  if(kind==VA_KILN_PUT&&from>=0&&from<VF_SLOTS&&to>=0&&to<2){
   VFStack *s=&p.bag[from],*d=&c->bag[to];if(!s->count)return reply(msg,"Выбери предмет");
   if(to==0&&!cook_result(s->id))return reply(msg,"Это не готовится в печи");
   if(to==1&&!burn(s->id))return reply(msg,"Нужно топливо");
   if(d->count&&strcmp(d->id,s->id))return reply(msg,"Ячейка занята");
   if(to==0&&!d->count)c->progress=0;
   return move_stack(s,d,0,msg);
  }
  if(kind==VA_KILN_TAKE&&from>=0&&from<3){
   VFStack *s=&c->bag[from];if(!s->count)return reply(msg,"Ячейка пуста");
   VFStack next[VF_SLOTS];memcpy(next,p.bag,sizeof(next));
   if(!store(next,s->id,s->count))return reply(msg,"Нет места в рюкзаке");
   memcpy(p.bag,next,sizeof(next));solo_learn_item(s->id);memset(s,0,sizeof(*s));
   if(from==0)c->progress=0;
   return reply(msg,NULL);
  }
 }
 return reply(msg,"Неверная ячейка");
}
static void tick_containers(double dt){
 for(int i=0;i<container_count;i++){
  Container *c=&containers[i];if(c->b!=KILN)continue;
  const char *output=cook_result(c->bag[0].id);
  int ready=output&&(!c->bag[2].count||(!strcmp(c->bag[2].id,output)&&c->bag[2].count<64));
  if(c->fuel<=1e-9&&ready&&c->bag[1].count){c->fuel=burn(c->bag[1].id);pop(&c->bag[1],1);}
  double used=fmin(dt,c->fuel);c->fuel-=used;
  if(!ready){c->progress=0;continue;}
  c->progress+=used;
  if(c->progress+1e-9<8)continue;
  c->progress=fmax(0,c->progress-8);pop(&c->bag[0],1);
  if(!c->bag[2].count)snprintf(c->bag[2].id,sizeof(c->bag[2].id),"%s",output);
  c->bag[2].count++;
 }
}
static int write_containers(FILE *f){
 if(fprintf(f,"%d\n",container_count)<0)return 0;
 for(int i=0;i<container_count;i++){
  const Container *c=containers+i;
  if(fprintf(f,"%d %d %d %d %.17g %.17g\n",c->x,c->y,c->z,c->b,c->fuel,c->progress)<0)return 0;
  int n=c->b==CHEST?27:3;
  for(int q=0;q<n;q++){
   const VFStack *s=c->bag+q;
   if(fprintf(f,"%s %d %d\n",s->count?s->id:"-",s->count,s->durability)<0)return 0;
  }
 }return 1;
}
static int read_containers(FILE *f){
 int n;if(fscanf(f,"%d",&n)!=1||n<0||n>VF_CONTAINERS)return 0;
 for(int i=0;i<n;i++){
  int x,y,z,b;double energy,progress;
  if(fscanf(f,"%d %d %d %d %lf %lf",&x,&y,&z,&b,&energy,&progress)!=6|| (b!=CHEST&&b!=KILN)||
     !world_coord(x,z)||y<1||y>=64||!isfinite(energy)||energy<0||energy>32||!isfinite(progress)||progress<0||progress>8||
     block(x,y,z)!=b||find_container(x,y,z)>=0)return 0;
  int k=ensure_container(x,y,z,b);if(k<0)return 0;Container *c=containers+k;c->fuel=energy;c->progress=progress;
  for(int q=0;q<(b==CHEST?27:3);q++)if(!read_stack(f,&c->bag[q]))return 0;
  if(b==KILN&&((c->bag[0].count&&!cook_result(c->bag[0].id))||(c->bag[1].count&&!burn(c->bag[1].id))))return 0;
 }return 1;
}
static int loot_item(const char *id,int n){
 VFStack next[VF_SLOTS];memcpy(next,p.bag,sizeof(next));
 if(!store(next,id,n))return 0;
 memcpy(p.bag,next,sizeof(p.bag));return 1;
}
static int deepwater(int x,int y,int z){
 if(block(x,y-1,z)!=WATER)return 0;
 for(int i=0;i<4;i++){
  int a=x+cardinal[i][0],b=z+cardinal[i][1];
  if(block(a,y+1,b)!=AIR||block(a,y,b)!=WATER||block(a,y-1,b)!=WATER)return 0;
 }return 1;
}
static int live_cast(void){
 if(world_gen==2){
  BPhVec eye={p.x,p.y+p.eye,p.z},d={cast.bx-p.x,cast.by+.06-p.y-p.eye,cast.bz-p.z};
  double len=hypot(hypot(d.x,d.y),d.z);
  if(last.slot!=cast.slot||strcmp(p.bag[last.slot].id,"fishing_rod")||len>12.2||
     !is_water(block(cast.x,cast.y,cast.z))||block(cast.x,cast.y+1,cast.z)!=AIR)return 0;
  if(len>.01){d.x/=len;d.y/=len;d.z/=len;if(br_block_ray(parity_physics(),eye,d,len).id)return 0;}
  return 1;
 }
 double dx=cast.bx-p.x,dy=cast.by-p.y-p.eye,dz=cast.bz-p.z,L=hypot(hypot(dx,dy),dz);
 if(last.slot!=cast.slot||strcmp(p.bag[last.slot].id,"fishing_rod")||L>12.2||
    block(cast.x,cast.y,cast.z)!=WATER||block(cast.x,cast.y+1,cast.z)!=AIR)return 0;
 for(double t=.2;t<L-.1;t+=.18)
  if(solid_at((int)floor(p.x+dx*t/L),(int)floor(p.y+p.eye+dy*t/L),(int)floor(p.z+dz*t/L)))return 0;
 return 1;
}
static void clear_cast(void){cast.active=0;p.fishing=0;p.bite=0;}
static void tick_fishing(void){
 if(!cast.active)return;
 if(world_gen==2&&p.time>cast.at+2.8){clear_cast();solo_tell("Рыба сорвалась",2);return;}
 if(!live_cast()){clear_cast();solo_tell("Леска смотана",2);return;}
 if(p.time>cast.at+2.8){clear_cast();solo_tell("Рыба сорвалась",2);return;}
 if(world_gen==2&&cast.deep&&!deepwater(cast.x,cast.y,cast.z))cast.deep=0;
 p.bite=p.time>=cast.at;
}
static int fish_use(char *msg){
 if(cast.active){
  if(!live_cast()){clear_cast();return reply(msg,"Леска смотана");}
  if(p.time<cast.at){clear_cast();solo_tell("Рано: дождись поклёвки",2);return reply(msg,NULL);}
  if(p.time>cast.at+2.8){clear_cast();return reply(msg,"Рыба сорвалась");}
  const char *loot="raw_fish";
  if(world_gen==2){
   VFStack *s=&p.bag[last.slot];if(s->durability&&--s->durability==0)pop(s,1);
   if(cast.deep&&deepwater(cast.x,cast.y,cast.z)){
    double r=parity_random();
    loot=r<.01?"diamond":r<.04?"gold_ingot":r<.10?"iron_ingot":"raw_fish";
    if(!strcmp(loot,"raw_fish"))field_solo_amount(VF_F_ANGLING,cast.x,cast.z);
   }
   if(!loot_item(loot,1)&&!parity_fishing_drop(loot)){clear_cast();return reply(msg,"Слишком много предметов в мире");}
   clear_cast();solo_tell(!strcmp(loot,"raw_fish")?"Улов: свежая рыба":"Сокровище!",2.5);return reply(msg,NULL);
  }
  uint32_t r=key(cast.x,(int)fmod(p.time*60,1073741824.),cast.z)%100;
  if(cast.deep&&deepwater(cast.x,cast.y,cast.z))loot=r<1?"diamond":r<4?"gold_ingot":r<10?"iron_ingot":"raw_fish";
  if(!loot_item(loot,1)&&!field_solo_drop_fish(loot))return reply(msg,"Освободи одну ячейку");
  if(!strcmp(loot,"raw_fish")&&cast.deep&&deepwater(cast.x,cast.y,cast.z))field_solo_amount(VF_F_ANGLING,cast.x,cast.z);
  VFStack *s=&p.bag[last.slot];if(s->durability&&--s->durability==0)pop(s,1);
  clear_cast();solo_tell(!strcmp(loot,"raw_fish")?"Улов: свежая рыба":"Сокровище!",2.5);return reply(msg,NULL);
 }
 double cp=cos(last.pitch),dx=sin(last.yaw)*cp,dy=sin(last.pitch),dz=cos(last.yaw)*cp;
 if(dy>=-.01)return reply(msg,"Наведи прицел на воду");
 if(world_gen==2){
  BPhVec eye={p.x,p.y+p.eye,p.z},d={dx,dy,dz};
  double reach=br_block_ray(parity_physics(),eye,d,12.).t;
  for(int y=(int)floor(eye.y);y>=0&&y+1>=eye.y+dy*reach;y--){
   for(int level=0;level<=7;level++){
    int b=level?37+level:WATER;double top=y+(level?(8-level)/9.:.94);
    double t=(top-eye.y)/dy;if(t<.05||t>=reach)continue;
    double xx=eye.x+dx*t,zz=eye.z+dz*t;int x=(int)floor(xx),z=(int)floor(zz);
    if(block(x,y,z)==b&&block(x,y+1,z)==AIR){
     cast.active=1;cast.x=x;cast.y=y;cast.z=z;cast.slot=last.slot;
     cast.bx=xx;cast.by=top;cast.bz=zz;cast.deep=deepwater(x,y,z);
     double r=parity_random();cast.at=p.time+(cast.deep?15+10*r:32+16*r);
     p.fishing=1;p.bob_x=xx;p.bob_y=top;p.bob_z=zz;p.bite=0;
     solo_tell(cast.deep?"Поплавок в глубокой воде":"Поплавок на мели: клёв реже",2.8);
     return reply(msg,NULL);
    }
   }
  }
  return reply(msg,"Наведи прицел на поверхность воды не дальше 12 блоков");
 }
 for(double t=.08;t<=12;t+=.045){
  double x=p.x+dx*t,y=p.y+p.eye+dy*t,z=p.z+dz*t;
  int a=(int)floor(x),b=(int)floor(y),c=(int)floor(z),v=block(a,b,c);
  if(v==WATER&&block(a,b+1,c)==AIR){
   cast.active=1;cast.x=a;cast.y=b;cast.z=c;cast.bx=x;cast.by=b+.96;cast.bz=z;
   cast.slot=last.slot;cast.deep=deepwater(a,b,c);
   double r=(double)key(a,(int)fmod(p.time*60,1073741824.),c)/UINT32_MAX;
   cast.at=p.time+(cast.deep?15+10*r:32+16*r);
   p.fishing=1;p.bob_x=x;p.bob_y=cast.by;p.bob_z=z;p.bite=0;
   solo_tell(cast.deep?"Поплавок в глубокой воде":"Поплавок на мели: клёв реже",2.8);return reply(msg,NULL);
  }
  if(solid_at(a,b,c))break;
 }
 return reply(msg,"Наведи прицел на открытую воду до 12 блоков");
}
