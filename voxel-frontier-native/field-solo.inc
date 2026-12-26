/* State and bounds mirror commissions.go. World and inventory mutations occur
   only through the solo engine; these hooks track validated game results. */
enum { FIELD_MAX_MARKS=99999, FIELD_MAX_CELLS=4 };
typedef struct{int x,y,z;} FieldPoint;
static struct {
 uint64_t rev;
 int id,count,ncells,claimed_day,marks,supplies;
 FieldPoint origin,cell[FIELD_MAX_CELLS];
} field_solo;
static const int field_goals[]={0,4,6,4,3,3,3};
static const int field_groups[]={0,1,1,2,4,0,4};
static int field_solo_day(void){return isfinite(p.time)&&p.time>=0?1+(int)fmin(floor(p.time/600.),1e9):1;}
static void field_solo_board(int *out){
 int day=field_solo_day();
 out[1]=VF_F_SCOUT;
 if(day%3==0){out[0]=VF_F_TIMBER;out[2]=VF_F_ANGLING;}
 else if(((uint32_t)day^p.seed)&1){out[0]=VF_F_STONE;out[2]=VF_F_TORCHES;}
 else{out[0]=VF_F_TIMBER;out[2]=VF_F_GARDEN;}
}
static int field_solo_same(FieldPoint a,FieldPoint b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static int field_solo_have(FieldPoint a){
 for(int i=0;i<field_solo.ncells;i++)if(field_solo_same(a,field_solo.cell[i]))return 1;
 return 0;
}
static int field_solo_count(void){
 if(field_solo.id==VF_F_TORCHES){
  int n=0;for(int i=0;i<field_solo.ncells;i++){FieldPoint c=field_solo.cell[i];n+=block(c.x,c.y,c.z)==45;}return n;
 }
 return field_solo.id==VF_F_TIMBER||field_solo.id==VF_F_STONE||field_solo.id==VF_F_ANGLING?
   field_solo.count:field_solo.ncells;
}
static VFFieldCard field_solo_card(int id){
 VFFieldCard c={.id=id,.goal=field_goals[id]};
 int group=field_groups[id];
 if(group&&!(group&field_solo.supplies)){
  c.supply=group==1?VF_FS_TORCH:group==2?VF_FS_BREAD:VF_FS_BANDAGE;
  c.supply_count=group==1?2:1;
 }
 return c;
}
static VFField field_solo_view(void){
 VFField o={.available=1,.rev=field_solo.rev,.day=field_solo_day(),.marks=field_solo.marks};
 o.claimed=field_solo.claimed_day>=o.day;
 int board[3];field_solo_board(board);
 for(int i=0;i<3;i++)o.board[i]=field_solo_card(board[i]);
 if(field_solo.id){o.active=field_solo_card(field_solo.id);o.active.count=field_solo_count();}
 return o;
}
static void field_solo_clear(void){
 field_solo.id=field_solo.count=field_solo.ncells=0;field_solo.origin=(FieldPoint){0};
}
static int field_solo_action(int action,const char *name,char *msg){
 int id;
 if(!name)return reply(msg,"Такого поручения нет");
 for(id=1;id<=VF_F_GARDEN;id++)if(!strcmp(vf_field_id(id),name))break;
 if(id>VF_F_GARDEN)return reply(msg,"Такого поручения нет");
 int day=field_solo_day();
 if(action==VA_FIELD_ACCEPT){
  if(field_solo.id)return reply(msg,"Сначала выполни или отмени взятое поручение");
  if(field_solo.claimed_day>=day)return reply(msg,"Сегодня отметка уже получена");
  if(field_solo.marks>=FIELD_MAX_MARKS)return reply(msg,"Журнал заполнен");
  int board[3];field_solo_board(board);
  if(id!=board[0]&&id!=board[1]&&id!=board[2])return reply(msg,"Это поручение уже сменилось");
  field_solo_clear();field_solo.id=id;
  field_solo.origin=(FieldPoint){nfdiv((int)floor(p.x),16),0,nfdiv((int)floor(p.z),16)};
 }else{
  if(!field_solo.id||field_solo.id!=id)return reply(msg,"Поручение уже изменилось");
  if(action==VA_FIELD_CLAIM){
   if(field_solo.claimed_day>=day)return reply(msg,"Сегодня отметка уже получена");
   if(field_solo.marks>=FIELD_MAX_MARKS)return reply(msg,"Журнал заполнен");
   if(field_solo_count()<field_goals[id])return reply(msg,"Поручение ещё не выполнено");
   int group=field_groups[id];
   if(group&&!(group&field_solo.supplies)){
    if(!loot_item(group==1?"torch":group==2?"bread":"bandage",group==1?2:1))
     return reply(msg,"Освободи место в рюкзаке для припасов");
    field_solo.supplies|=group;
   }
   field_solo.marks++;field_solo.claimed_day=day;solo_tell("Поручение закрыто · +1 полевая отметка",3.5);
  }
  field_solo_clear();
 }
 field_solo.rev++;return reply(msg,NULL);
}
static void field_solo_site(int id,int x,int y,int z){
 if(field_solo.id!=id)return;
 if(id==VF_F_TORCHES){
  int keep=0;
  for(int i=0;i<field_solo.ncells;i++){
   FieldPoint c=field_solo.cell[i];if(block(c.x,c.y,c.z)==45)field_solo.cell[keep++]=c;
  }
  field_solo.ncells=keep;
 }
 FieldPoint a={x,y,z};
 if(field_solo.ncells>=field_goals[id]||field_solo_have(a))return;
 field_solo.cell[field_solo.ncells++]=a;field_solo.rev++;
}
static void field_solo_amount(int id,int x,int z){
 if(field_solo.id!=id||depth_x(x)||!world_coord(x,z)||field_solo.count>=field_goals[id])return;
 field_solo.count++;field_solo.rev++;
}
static int field_solo_drop_fish(const char *id){
 if(drop_count>=DROP_MAX-VF_SLOTS)return 0;
 VFStack s={.count=1};snprintf(s.id,sizeof(s.id),"%s",id);
 return add_drop(s,p.x,p.y+.4,p.z,1);
}
static void field_solo_mined(int b,int x,int y,int z,int natural){
 if(!natural||depth_x(x))return;
 if(world_gen==2){
  if(b==STONE||b==65)field_solo_amount(VF_F_STONE,x,z);
  if(field_solo.id==VF_F_TIMBER&&field_natural_trunk(b,x,y,z))field_solo_amount(VF_F_TIMBER,x,z);
  return;
 }
 if(b==STONE||b==64)field_solo_amount(VF_F_STONE,x,z);
 if(b==LOG||b==20||b==22||b==24||b==68){
  int h=terr(x,z);
  if(world_gen&&(site_at(x,z).valid||geo_tree(x,z,geo_biome(x,z,h),h)!=1))return;
  if(y>h&&y<=h+4)field_solo_amount(VF_F_TIMBER,x,z);
 }
}
static double field_solo_ground(int x,int z){
 for(int y=63;y>=1;y--){
  int b=block(x,y,z);
  if(!solid_at(x,y,z)||is_door(b)||btr_is_foliage(b)||btr_is_trunk(b)||
    (world_gen!=2&&(b==28||b==31||b==32)))continue;
  return y+((is_shape(b)&&shape_state(b)==0)?.5:1.);
 }
 return 2.;
}
static void field_solo_walk(double ox,double oz){
 if(field_solo.id!=VF_F_SCOUT||!grounded||in_depths())return;
 double d=hypot(p.x-ox,p.z-oz);
 if(d<.01||d>.55)return;
 int x=(int)floor(p.x),z=(int)floor(p.z);
 int cx=nfdiv(x,16),cz=nfdiv(z,16),lx=x-cx*16,lz=z-cz*16;
 if(cx< -128||cx>=128||cz< -128||cz>=128||lx<4||lx>11||lz<4||lz>11||
    field_solo_same((FieldPoint){cx,0,cz},field_solo.origin))return;
 if(water_at(p.x,p.y+.4,p.z)||p.y<field_solo_ground(x,z)-.35)return;
 field_solo_site(VF_F_SCOUT,cx,0,cz);
}
static int field_solo_write(FILE *f){
 if(fprintf(f,"%llu %d %d %d %d %d %d %d %d\n",(unsigned long long)field_solo.rev,field_solo.id,
   field_solo.count,field_solo.ncells,field_solo.claimed_day,field_solo.marks,field_solo.supplies,
   field_solo.origin.x,field_solo.origin.z)<0)return 0;
 for(int i=0;i<field_solo.ncells;i++)if(fprintf(f,"%d %d %d\n",field_solo.cell[i].x,field_solo.cell[i].y,field_solo.cell[i].z)<0)return 0;
 return 1;
}
static int field_solo_read(FILE *f){
 unsigned long long rev;
 int n=0,id=0,count=0;
 if(fscanf(f,"%llu %d %d %d %d %d %d %d %d",&rev,&id,&count,&n,&field_solo.claimed_day,
   &field_solo.marks,&field_solo.supplies,&field_solo.origin.x,&field_solo.origin.z)!=9)return 0;
 if(rev>=9007199254740992ULL||id<0||id>VF_F_GARDEN||n<0||n>FIELD_MAX_CELLS||
   n>field_goals[id]||count<0||count>field_goals[id]||field_solo.claimed_day<0||
   field_solo.claimed_day>field_solo_day()||field_solo.marks<0||field_solo.marks>FIELD_MAX_MARKS||
   field_solo.supplies<0||field_solo.supplies>7)return 0;
 int is_site=id==VF_F_TORCHES||id==VF_F_GARDEN||id==VF_F_SCOUT;
 if((is_site&&count)||(!is_site&&n))return 0;
 field_solo.rev=(uint64_t)rev;field_solo.id=id;field_solo.count=count;field_solo.ncells=0;
 for(int i=0;i<n;i++){
  FieldPoint p0;
  if(fscanf(f,"%d %d %d",&p0.x,&p0.y,&p0.z)!=3||field_solo_have(p0))return 0;
  if(id==VF_F_SCOUT){
   if(p0.y||p0.x< -128||p0.x>127||p0.z< -128||p0.z>127||field_solo_same(p0,field_solo.origin))return 0;
  }else if(p0.y<1||p0.y>=64||!world_coord(p0.x,p0.z))return 0;
  field_solo.cell[field_solo.ncells++]=p0;
 }
 return 1;
}
