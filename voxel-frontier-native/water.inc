/* Fluid IDs and rules follow water.go. Keep terrain work bounded at 96 cells / 250ms. */
enum {WQ=65536, WHASH=2*WQ};
typedef struct {int x,y,z;} WetCell;
static WetCell wet_cells[WQ];
static unsigned wet_table[WHASH],wet_head,wet_count;
static double wet_clock;
static const WetCell wet_dir[]={{0,-1,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},{0,1,0}};
static unsigned wet_hash(WetCell v){return key(v.x,v.y,v.z)&(WHASH-1);}
static unsigned wet_find(WetCell v){
 unsigned h=wet_hash(v);
 while(wet_table[h]){
  WetCell q=wet_cells[wet_table[h]-1];
  if(q.x==v.x&&q.y==v.y&&q.z==v.z)break;
  h=(h+1)&(WHASH-1);
 }
 return h;
}
static void queue_water(int x,int y,int z){
 if(y<1||y>=64||!world_coord(x,z)||wet_count==WQ)return;
 WetCell c={x,y,z};
 unsigned j=wet_find(c);
 if(wet_table[j])return;
 unsigned i=(wet_head+wet_count)&(WQ-1);
 wet_cells[i]=c;wet_count++;wet_table[j]=i+1;
}
static WetCell pop_water(void){
 WetCell c=wet_cells[wet_head];unsigned hole=wet_find(c);
 wet_table[hole]=0;
 for(unsigned j=(hole+1)&(WHASH-1);wet_table[j];j=(j+1)&(WHASH-1)){
  unsigned from=wet_hash(wet_cells[wet_table[j]-1]);
  if(((hole-from)&(WHASH-1))<((j-from)&(WHASH-1))){
   wet_table[hole]=wet_table[j];wet_table[j]=0;hole=j;
  }
 }
 wet_head=(wet_head+1)&(WQ-1);wet_count--;
 return c;
}
static void water_changed(int x,int y,int z,int old,int next){
 int fluid=is_water(old)||is_water(next);
 if(fluid)queue_water(x,y,z);
 for(int i=0;i<6;i++){
  WetCell d=wet_dir[i];
  if(fluid||is_water(block(x+d.x,y+d.y,z+d.z))){
   queue_water(x,y,z);queue_water(x+d.x,y+d.y,z+d.z);
  }
 }
}
static void reset_water(void){
 memset(wet_table,0,sizeof(wet_table));wet_head=wet_count=0;wet_clock=0;
}
static void restore_water(void){
 /* Save stores edits but not the queue. Revisit fluid edits and neighbours of edits. */
 for(unsigned i=0;i<edit_count;i++){
  Edit *e=&edit[i];
  water_changed(e->x,e->y,e->z,local_block(e->x,e->y,e->z),e->b);
 }
}
static int water_level(int b){return b==WATER?0:b>=38&&b<=44?b-37:8;}
static double water_height(int b){return b==WATER?.94:is_water(b)?(8-water_level(b))/9.:0;}
static int water_at(double x,double y,double z){
 int a=(int)floor(x),b=(int)floor(y),c=(int)floor(z),w=block(a,b,c);
 return is_water(w)&&(is_water(block(a,b+1,c))||y-b<water_height(w));
}
static void tick_water(double dt){
 wet_clock+=dt;if(wet_clock+1e-9<.25)return;
 wet_clock=fmod(wet_clock+.000000001,.25);
 unsigned n=wet_count<96?wet_count:96;
 for(unsigned i=0;i<n;i++){
  WetCell q=pop_water();
  int b=block(q.x,q.y,q.z);
  if(b==WATER||(b!=AIR&&!is_water(b)))continue;
  int v=water_level(block(q.x,q.y+1,q.z));
  int level=v==0?1:v;
  for(int j=1;j<=4;j++){
   WetCell d=wet_dir[j];int x=q.x+d.x,z=q.z+d.z;
   if(!solid_at(x,q.y-1,z))continue;
   v=water_level(block(x,q.y,z))+1;
   if(v<level)level=v;
  }
  int want=level<=7?37+level:AIR;
  if(want!=b)(void)put(q.x,q.y,q.z,want);
 }
}
static int bucket_use(VFStack *held,char *msg){
 if(!strcmp(held->id,"bucket")){
  double cp=cos(last.pitch),dx=sin(last.yaw)*cp,dy=sin(last.pitch),dz=cos(last.yaw)*cp;
  for(int i=0;i<=125;i++){
   double d=i*.04,x=p.x+dx*d,y=p.y+p.eye+dy*d,z=p.z+dz*d;
   int a=(int)floor(x),b=(int)floor(y),c=(int)floor(z),v=block(a,b,c);
   if(v==WATER){
    if(!put(a,b,c,AIR))return reply(msg,"Не удалось забрать источник");
    *held=(VFStack){"water_bucket",1,0};return reply(msg,NULL);
   }
   if(is_door(v)||is_shape(v)){
    if(point_inside(v,x-a,y-b,z-c))break;
   }else if(solid_at(a,b,c))break;
  }
  return reply(msg,"Нужен источник воды");
 }
 if(!hit.b)return reply(msg,"Нет поверхности");
 int x=hit.side_x,y=hit.side_y,z=hit.side_z;
 if(abs(x-hit.x)+abs(y-hit.y)+abs(z-hit.z)!=1||block(x,y,z)!=AIR||
    !put(x,y,z,WATER))return reply(msg,"Место занято");
 *held=(VFStack){"bucket",1,0};return reply(msg,NULL);
}
