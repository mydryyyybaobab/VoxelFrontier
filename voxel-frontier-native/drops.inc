/* Native counterpart to self-contained Go item drops: gravity, line-of-sight,
   pickup cooldown and a lifetime in simulation time rather than wall time. */
enum { DROP_MAX=512 };
typedef struct { double x,y,z,vy,born; VFStack item; } NativeDrop;
static NativeDrop drops[DROP_MAX];
static int drop_count;
static int drop_blocked(double x,double y,double z,double radius,double height){
 if(y<0||!world_coord((int)floor(x),(int)floor(z)))return 1;
 for(int i=(int)floor(x-radius+.001);i<=(int)floor(x+radius-.001);i++)
 for(int j=(int)floor(y+.001);j<=(int)floor(y+height-.001);j++)
 for(int k=(int)floor(z-radius+.001);k<=(int)floor(z+radius-.001);k++){
  if(j>=64)continue;
  int b=block(i,j,k);
  if(is_shape(b)||is_door(b)){
   Box boxes[2];int n=geometry(b,boxes);
   for(int m=0;m<n;m++){
    Box a=boxes[m];
    if(x+radius>i+a.ax+.001&&x-radius<i+a.bx-.001&&y+height>j+a.ay+.001&&y<j+a.by-.001&&
       z+radius>k+a.az+.001&&z-radius<k+a.bz-.001)return 1;
   }
  }else if(b!=67&&solid_at(i,j,k))return 1;
 }
 return 0;
}
static int add_drop(VFStack item,double x,double y,double z,double launch){
 if(drop_count>=DROP_MAX||!item.count)return 0;
 drops[drop_count++]=(NativeDrop){x,y,z,launch,p.time,item};return 1;
}
static int drop_held(int slot,char *msg){
 if(slot<0||slot>=VF_SLOTS||!p.bag[slot].count)return reply(msg,"Нет предмета");
 if(drop_count>=DROP_MAX-VF_SLOTS)return reply(msg,"Слишком много выброшенных предметов");
 double x=p.x,y=p.y+.2,z=p.z;
 if(drop_blocked(x,y,z,.11,.24))return reply(msg,"Нет места для предмета");
 for(int i=1;i<=10;i++){
  double t=i*.1,xx=p.x+sin(last.yaw)*t,zz=p.z+cos(last.yaw)*t;
  if(drop_blocked(xx,y,zz,.11,.24))break;
  x=xx;z=zz;
 }
 VFStack a=p.bag[slot];a.count=1;
 if(!add_drop(a,x,y,z,0))return reply(msg,"Нет места для предмета");
 pop(p.bag+slot,1);return reply(msg,NULL);
}
static int death_drops(void){
 int count=0;for(int i=0;i<VF_SLOTS;i++)if(p.bag[i].count)count++;
 if(!count||count>DROP_MAX-drop_count)return 0;
 for(int i=0;i<VF_SLOTS;i++)if(p.bag[i].count)add_drop(p.bag[i],p.x,p.y,p.z,0);
 memset(p.bag,0,sizeof(p.bag));return 1;
}
static int drop_visible(const NativeDrop *d){
 double x=d->x-p.x,y=d->y+.14-(p.y+.7),z=d->z-p.z;
 double body_y=d->y-(p.y+.7);
 if(x*x+body_y*body_y+z*z>=1.65*1.65)return 0;
 for(int i=1;i<20;i++){
  double k=i/20.;
  if(drop_blocked(p.x+k*x,p.y+.7+k*y,p.z+k*z,.015,.03))return 0;
 }
 return 1;
}
static int recover_drop(const VFStack *s){
 if(s->durability){
  for(int i=0;i<VF_SLOTS;i++)if(!p.bag[i].count){p.bag[i]=*s;solo_learn_item(s->id);return 1;}
  return 0;
 }
 if(!loot_item(s->id,s->count))return 0;
 solo_learn_item(s->id);return 1;
}
static void tick_drops(double dt){
 for(int i=drop_count-1;i>=0;i--){
  NativeDrop *d=drops+i;
  double age=p.time-d->born;
  int gone=age>300;
  if(!gone&&!solo_afk()&&fabs(p.x-d->x)<40&&fabs(p.z-d->z)<40){
   d->vy=fmax(-18,d->vy-18*dt);
   int n=(int)ceil(fabs(d->vy*dt)/.1);if(n<1)n=1;
   for(int j=0;j<n;j++){
    double y=d->y+d->vy*dt/n;
    if(y<1||drop_blocked(d->x,y,d->z,.11,.24)){d->vy=0;break;}
    d->y=y;
   }
  }
  if(!gone&&!solo_afk()&&age>=.8&&drop_visible(d)&&recover_drop(&d->item))gone=1;
  if(gone){drop_count--;memmove(d,d+1,(size_t)(drop_count-i)*sizeof(*d));}
 }
}
static int write_drops(FILE *f){
 if(fprintf(f,"%d\n",drop_count)<0)return 0;
 for(int i=0;i<drop_count;i++){
  const NativeDrop *d=drops+i;
  if(fprintf(f,"%.17g %.17g %.17g %.17g %.17g %s %d %d\n",d->x,d->y,d->z,d->vy,d->born,d->item.id,d->item.count,d->item.durability)<0)return 0;
 }
 return 1;
}
static int read_drops(FILE *f){
 int n;if(fscanf(f,"%d",&n)!=1||n<0||n>DROP_MAX)return 0;
 for(int i=0;i<n;i++){
  NativeDrop d={0};
  if(fscanf(f,"%lf %lf %lf %lf %lf",&d.x,&d.y,&d.z,&d.vy,&d.born)!=5||
    !isfinite(d.x)||!isfinite(d.y)||!isfinite(d.z)||!isfinite(d.vy)||!isfinite(d.born)||
    fabs(d.x)>=8320||fabs(d.z)>=2048||!world_coord((int)floor(d.x),(int)floor(d.z))||
    d.y<0||d.y>66.2||d.vy< -18||d.vy>3||d.born< -300||d.born>p.time||!read_stack(f,&d.item)||!d.item.count)return 0;
  drops[drop_count++]=d;
 }
 return 1;
}
