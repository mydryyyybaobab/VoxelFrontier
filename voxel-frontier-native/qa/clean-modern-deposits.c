/* Continues only the isolated seed-39 iron save from clean-modern-iron.c. */
#define main clean_stone_survival_main
#include "clean-modern-survival.c"
#undef main
enum { E=17, F=64, NN=F*F };
static uint8_t rock[E*E*64],reserved[E*E];
static int mx,mz,tx,ty,tz;
static int way[48][3],fa,fb,want_portal;
static short ground[NN],back[NN],waiting[NN];
static int index2(int x,int z){x-=mx;z-=mz;if(x<0||z<0||x>=E||z>=E)return -1;return z*E+x;}
static int r(int x,int y,int z){
 int i=index2(x,z);return i<0||y<0||y>=64?255:rock[y*E*E+i];
}
static int support(int b){return (b>=1&&b<=15&&b!=4&&b!=5)||b==17||b==29;}
static int unsafe(int b){return b==16||(b>=38&&b<=44)||b==59||b==255;}
static void explore_ore_column(int cx,int cz){
 memset(reserved,0,sizeof reserved);mx=cx-E/2;mz=cz-E/2;
 for(int az=floor16(mz);az<=floor16(mz+E-1);az++)for(int ax=floor16(mx);ax<=floor16(mx+E-1);ax++){
  uint8_t c[VF_CHUNK];demand(vf_chunk(ax,az,c),"read generated ore plan");
  for(int z=az*16;z<(az+1)*16;z++)for(int x=ax*16;x<(ax+1)*16;x++){
   int k=index2(x,z);if(k<0)continue;
   for(int y=0;y<64;y++)rock[y*E*E+k]=c[(y*16+z-az*16)*16+x-ax*16];
  }
 }
}
static int route_find(int x,int y,int z,int used,int limit){
 if(x==tx&&y==ty&&z==tz)return used;
 int k=index2(x,z),left=limit-used;
 if(k<0||reserved[k]||y<ty||left<abs(x-tx)+abs(z-tz)||left<y-ty||y==0||!support(r(x,y-1,z)))return 0;
 if(unsafe(r(x,y,z))||unsafe(r(x,y+1,z))||unsafe(r(x,y+2,z)))return 0;
 reserved[k]=1;
 static const int d[][2]={{1,0},{0,1},{-1,0},{0,-1}};
 for(int dy=-1;dy<=0;dy++)for(int i=0;i<4;i++){
  int xx=x+d[i][0],zz=z+d[i][1],yy=y+dy;
  if(xx==tx&&zz==tz&&(yy!=ty||dy!=0))continue; /* finish with a level exit */
  way[used][0]=xx;way[used][1]=yy;way[used][2]=zz;
  int n=route_find(xx,yy,zz,used+1,limit);if(n)return n;
 }
 reserved[k]=0;return 0;
}
static int idx(int x,int z){x-=fa;z-=fb;return x>=0&&x<F&&z>=0&&z<F?z*F+x:-1;}
static int surface(int x,int z){
 for(int y=38;y>=18;y--){
  int b=at(x,y,z);
  if(unsafe(b))return 0;
  if(b==4||b==68||b==20||b==22||b==24)return 0;
  if(support(b))return !at(x,y+1,z)&&!at(x,y+2,z)?y+1:0;
 }
 return 0;
}
static void surface_route(int bx,int bz){
 int x=(int)floor(s.x),z=(int)floor(s.z);
 fa=(x+bx)/2-F/2;fb=(z+bz)/2-F/2;
 int a=idx(x,z),b=idx(bx,bz),n=0;
 demand(a>=0&&b>=0,"surface route bounds");
 memset(ground,-1,sizeof ground);memset(back,-1,sizeof back);
 ground[a]=(short)floor(s.y);back[a]=(short)a;waiting[n++]=(short)a;
 static const int d[][2]={{1,0},{0,1},{-1,0},{0,-1}};
 for(int j=0;j<n&&back[b]<0;j++){
  int p=waiting[j],px=fa+p%F,pz=fb+p/F;
  for(int i=0;i<4;i++){
   int x2=px+d[i][0],z2=pz+d[i][1],q=idx(x2,z2);
   if(q<0||back[q]>=0)continue;
   if(ground[q]<0)ground[q]=(short)surface(x2,z2);
   if(!ground[q]||abs(ground[q]-ground[p])>1)continue;
   back[q]=(short)p;waiting[n++]=(short)q;
  }
 }
 demand(back[b]>=0,"bounded dry surface route");
 short path[NN];int k=0;
 for(int p=b;p!=a;p=back[p])path[k++]=(short)p;
 for(int j=k-1;j>=0;j--)step_to(fa+path[j]%F+.5,fb+path[j]/F+.5,"walk to safe mine entrance");
}
static void collect_ore(int x,int z,int y,int block_id,const char *name,const char *pickup,int sx,int sz){
 int tally=total(pickup);
 surface_route(sx,sz);
 int sy=(int)floor(s.y);
 explore_ore_column(x,z);
 tx=x;ty=y+1;tz=z;
 demand(r(x,y,z)==block_id,"natural ore at known coordinates");
 int n=0;for(int k=sy-ty;k<28&&!n;k++)n=route_find(sx,sy,sz,0,k);
 demand(n>0,"dry supported mine route");
 int prev=sy;
 for(int j=0;j<n;j++){
  int x2=way[j][0],y2=way[j][1],z2=way[j][2];
  for(int dy=y2<prev?2:1;dy>=0;dy--){
   int b=at(x2,y2+dy,z2);
   demand(!unsafe(b),"stop before unexpected water/lava");
   if(b)mine(x2,y2+dy,z2,b,b==3||b==9||b==10||b==12||b==13?slot("iron_pick"):0,"mineshaft");
  }
  step_to(x2+.5,z2+.5,"walk newly excavated dry passage");
  for(int t=0;t<65;t++)tick((VFInput){.active=1});
  if(fabs(s.y-y2)>=.60)fprintf(stderr,"planned foothold at %d %d %d; voxel %d and floor %d\n",x2,y2,z2,at(x2,y2,z2),at(x2,y2-1,z2));
  demand(fabs(s.y-y2)<.60,"safe step without falling deeper");
  prev=y2;
 }
 mine(x,y,z,block_id,slot("iron_pick"),name);
 for(int j=0;j<90;j++)tick((VFInput){.active=1});
 demand(total(pickup)>tally,pickup);
 if(want_portal&&block_id==13){
  demand(at(5,15,-8)==13,"adjacent natural copper ore");
  mine(5,15,-8,13,slot("iron_pick"),"copper");
  for(int j=0;j<100;j++)tick((VFInput){.active=1});
  if(total(pickup)<tally+2){
   mine(5,14,-8,13,slot("iron_pick"),"copper");
   step_to(5.5,-7.50,"collect adjacent copper drops");
   for(int j=0;j<96;j++)tick((VFInput){.active=1});
  }
  demand(total(pickup)>=tally+2,"two naturally mined copper pieces");
 }
 for(int j=n-2;j>=0;j--)step_to(way[j][0]+.5,way[j][2]+.5,"walk out of tested ore mine");
 step_to(sx+.5,sz+.5,"return to surface");
 printf("Reached and returned from natural %s, %d supported route cells.\n",name,n);
}
static void settle(int n){for(int i=0;i<n;i++)tick((VFInput){.active=1});}
static void load_kiln(const char *id,int to){
 int k=slot(id);demand(vf_action(VA_KILN_PUT,NULL,k,to,msg),"load kiln");refresh();
}
static void unload_kiln(void){
 demand(vf_action(VA_KILN_TAKE,NULL,2,0,msg),"recover smelted output");refresh();
}
static void tend_kiln(int n){
 int sword=slot("stone_sword");
 for(int j=0;j<n;j++){
  VFInput in={.active=1,.slot=sword};
  float best=5.f;
  for(int k=0;k<s.actor_count;k++){
   const VFActor *a=&s.actors[k];
   float d=(float)hypot(a->x-s.x,a->z-s.z);
   if(a->type==1&&d<best&&fabs(a->y-s.y)<1.7){
    best=d;in=aim(a->x,a->y+.8,a->z,sword);in.attack=1;
   }
  }
  tick(in);
  demand(s.deaths==0,"defend lit workshop while smelting");
 }
}
static void reopen_kiln(void){
 if(s.station!=VS_KILN){
  surface_route(0,2);
  use(0,.5,24.5,1.5,"reopen furnace after defense");
  demand(s.station==VS_KILN,"valid furnace within reach");
 }
}
static void earned_portal(const char *path){
 surface_route(-3,-8);
 mine(-3,21,-9,6,0,"natural sand");
 step_to(-2.5,-8.5,"approach sand drop");settle(90);
 demand(total("sand")>=1,"saved-world natural sand");
 surface_route(-9,-4);
 for(int y=23;y<=25;y++){
  demand(at(-9,y,-5)==4,"natural wood for portal smelting");
  mine(-9,y,-5,4,0,"fuel logs");settle(100);
 }
 demand(total("log")>=2,"renewable fuel physically picked up");
 surface_route(0,2);
 use(0,.5,24.5,1.5,"open original furnace");demand(s.station==VS_KILN,"furnace station");
 if(s.storage[1].count){demand(vf_action(VA_KILN_TAKE,NULL,1,0,msg),"empty old kiln fuel");refresh();}
 load_kiln("copper_ore",0);load_kiln("log",1);tend_kiln(1025);reopen_kiln();
 demand(s.storage[2].count>=2&&!strcmp(s.storage[2].id,"copper_ingot"),"two genuine copper ingots");
 unload_kiln();
 if(s.storage[0].count){demand(vf_action(VA_KILN_TAKE,NULL,0,0,msg),"empty extra copper");refresh();}
 load_kiln("sand",0);tend_kiln(530);reopen_kiln();
 demand(s.storage[2].count>=1&&!strcmp(s.storage[2].id,"glass"),"genuine glass");unload_kiln();
 use(0,1.5,24.5,1.5,"open original bench");craft("depths_gate",1);
 demand(total("depths_gate")==1,"earned portal stone");
 demand(vf_action(VA_CLOSE,NULL,0,0,msg),"close portal bench");
 surface_route(-2,3);
 use(slot("depths_gate"),-1.5,23.8,2.5,"place gate away from occupied cells");
 demand(at(-2,24,2)==60,"placed gate in ordinary world");
 double return_x=s.x,return_z=s.z;
 use(0,-1.5,24.5,2.5,"enter earned gate");
 demand(s.dimension&&fabs(s.x-4112.5)<.01&&s.deaths==0,"genuine portal arrived in the Depths");
 demand(vf_close(msg)&&vf_open_existing(path,msg),"reload in entered Depths");refresh();
 demand(s.dimension&&fabs(s.x-4112.5)<.01,"Depths arrival saved");
 use(0,4110.5,30.5,.5,"return by the real exit gate");
 demand(!s.dimension&&hypot(s.x-return_x,s.z-return_z)<.65&&at(-2,24,2)==60&&!s.deaths,"original surface portal and safe return");
 printf("PASS: natural copper + sand + wood -> smelted glass/ingots -> earned Depths portal -> reload in Depths -> real return.\n");
}
int main(int argc,char **argv){
 demand(argc==2||(argc==3&&(!strcmp(argv[2],"--portal")||!strcmp(argv[2],"--portal-only"))),"path to actually earned seed-39 iron save [--portal|--portal-only]");
 want_portal=argc==3;
 demand(vf_open_existing(argv[1],msg),"open iron world");refresh();
 demand(s.seed==39&&s.world_gen==2&&total("iron_pick")==1&&s.deaths==0,"verified clean iron world");
 if(want_portal&&!strcmp(argv[2],"--portal-only")){demand(total("diamond")>=1&&total("copper_ore")>=2,"saved natural deposits");earned_portal(argv[1]);demand(vf_close(msg),"close portal save");return 0;}
 collect_ore(5,-7,14,13,"copper","copper_ore",4,-4);
 collect_ore(-8,-19,13,12,"diamond","diamond",-10,-16);
 demand(vf_close(msg)&&vf_open_existing(argv[1],msg),"reload ore progression");refresh();
 demand(total("diamond")>=1&&total("copper_ore")>=1&&!s.deaths,"natural diamonds and copper saved");
 printf("PASS: natural copper and first diamond, %u real inputs.\n",frames);
 if(want_portal)earned_portal(argv[1]);
 demand(vf_close(msg),"close ore save");
}
