/* Exercise generated village navigation and trading in the C simulation. */
#include "solo.c"
#include <assert.h>
static void stay(int frames){
 for(int j=0;j<frames;j++)vf_tick(&(VFInput){0},1);
}
int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT]={0};assert(vf_open_seed(argv[1],184763u,msg));
 Place s=resident_site;assert(s.valid&&s.kind==GEOVILLAGE);
 p.x=s.x+.5;p.z=s.z+.5;p.y=s.y+1.001;next_spawn=1e10;
 /* Starting in the well interferes with swimming state; stand just off it. */
 p.z+=2;
 double distance[RESIDENTS]={0};
 for(int i=0;i<RESIDENTS;i++)assert(mobs[i].alive);
 for(int j=0;j<3600;j++){
  V3 last_pos[RESIDENTS];
  for(int i=0;i<RESIDENTS;i++)last_pos[i]=(V3){mobs[i].x,mobs[i].y,mobs[i].z};
  if(j==600){
   /* Obstruct the farmer's next waypoint; must reroute, never walk through. */
   ResidentWalk *w=resident_walk;
   if(w->next<w->count){
    int q=w->path[w->next],x=resident_x(q),z=resident_z(q);
    if(hypot(x+.5-mobs[0].x,z+.5-mobs[0].z)>.8)
     assert(put(x,s.y+1,z,STONE));
   }
  }
  stay(1);
  for(int i=0;i<RESIDENTS;i++){
   Creature *m=&mobs[i];double step=hypot(m->x-last_pos[i].x,m->z-last_pos[i].z);
   assert(step<=1.15/60+1e-6&&m->y==last_pos[i].y);
   distance[i]+=step;
   assert(resident_cell((int)floor(m->x),(int)floor(m->z))>=0);
   assert(!collision(m->x,m->y,m->z,1.72));
  }
 }
 for(int i=0;i<RESIDENTS;i++)assert(distance[i]>.8);
 /* Directly exercise the same trade entry point invoked by the use action. */
 Creature before=mobs[0];p.x=before.x;p.z=before.z;p.y=before.y;
 assert(trade_open(0,msg));
 stay(420);assert(trader_valid()&&mobs[0].x==before.x&&mobs[0].z==before.z);
 assert(vf_action(VA_CLOSE,NULL,0,0,msg));
 p.x=s.x+.5;p.z=s.z+2.5;p.y=s.y+1.001;stay(360);
 assert(hypot(mobs[0].x-before.x,mobs[0].z-before.z)>.05);
 V3 saved[RESIDENTS];int roles[RESIDENTS];
 for(int i=0;i<RESIDENTS;i++){saved[i]=(V3){mobs[i].x,mobs[i].y,mobs[i].z};roles[i]=mobs[i].kind;}
 assert(vf_close(msg));assert(vf_open(argv[1],msg));
 for(int i=0;i<RESIDENTS;i++){
  assert(mobs[i].x==saved[i].x&&mobs[i].y==saved[i].y&&mobs[i].z==saved[i].z);
  assert(mobs[i].kind==roles[i]);
 }
 /* Reuse a real village floor plan. The exact Go layout is not active
    yet; insert its paired panel into this fixture's otherwise open doorway. */
 s=resident_site;assert(s.valid);
 int y=s.y+1,dx=s.x+6,dz=s.z+3;
 assert(put(dx,y,dz,DOOR_X)&&put(dx,y+1,dz,DOOR_X+4));
 memset(mobs+1,0,sizeof(mobs)-sizeof(*mobs));
 resident_bind(s);
 mobs[0].x=dx+.5;mobs[0].y=y+.001;mobs[0].z=dz-1.5;
 p.x=dx-.65;p.y=y+.001;p.z=dz-1.5;
 assert(trade_open(0,msg));
 mobs[4]=(Creature){.x=dx+.5,.y=y+.001,.z=dz-3.5,.alive=1,.kind=MOB_ZOMBIE,.hp=18};
 p.time+=.02;resident_tick(.02);
 assert(p.station==VS_NONE&&resident_walk[0].panic>0);
 p.x=s.x+.5;p.z=s.z-10.5;
 for(int i=0;i<400;i++){p.time+=.05;resident_tick(.05);}
 ResidentWalk *w=resident_walk;
 assert(w->inside&&w->panic>0&&w->door==resident_cell(dx,dz));
 assert(block(dx,y,dz)==DOOR_X&&block(dx,y+1,dz)==DOOR_X+4);
 assert(!resident_line(&mobs[0],&mobs[4]));
 mobs[4].z-=10;
 for(int i=0;i<60;i++){p.time+=.05;resident_tick(.05);}
 assert(w->inside&&w->panic>0);
 mobs[4].hp=0;
 for(int i=0;i<180;i++){p.time+=.05;resident_tick(.05);}
 assert(!w->inside&&!w->leaving&&w->panic==0);
 assert(block(dx,y,dz)==DOOR_X&&block(dx,y+1,dz)==DOOR_X+4);
 assert(vf_close(msg));
 puts("Native village: walking, trade pause, reload, zombie alert, door refuge, remembered threat and release.");
}
