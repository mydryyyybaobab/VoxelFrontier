/* Continue the fresh, genuinely earned Balance stone age. No grants,
 * no teleports, no player-state writes; navigation reads generated chunks. */
#define BALANCED_NATURAL_ENTRY balanced_natural_main
#include "balanced-natural-survival.c"
#undef BALANCED_NATURAL_ENTRY
static void carve(int x,int feet,int z,int descend){for(int d=descend?2:1;d>=0;d--)cut(x,feet+d,z,"stone_pick");demand(at(x,feet-1,z)>0,"natural footing");step_to(x+.5,z+.5,"walk excavated tunnel");demand(fabs(s.y-feet)<.55,"tunnel footing height");}
static int acceptable_ground(int b){return b==1||b==2||b==3||b==6||b==7||b==8||b==17||b==27||b==32||b==69||b==70||b==71||b==72;}
static void approach_village(int vx,int vz){
 int sx=(int)floor(s.x),sz=(int)floor(s.z),x0=(sx<vx?sx:vx)-12,z0=(sz<vz?sz:vz)-12;
 int x1=(sx>vx?sx:vx)+12,z1=(sz>vz?sz:vz)+12,W=x1-x0+1,H=z1-z0+1,N=W*H;
 int cx0=floor16(x0),cz0=floor16(z0),CW=floor16(x1)-cx0+1,CH=floor16(z1)-cz0+1;assert(N<20000);
 uint8_t *tiles=malloc((size_t)CW*CH*VF_CHUNK);int *height=malloc((size_t)N*sizeof(int)),*prev=malloc((size_t)N*sizeof(int)),*queue=malloc((size_t)N*sizeof(int));assert(tiles&&height&&prev&&queue);
 for(int j=0;j<CH;j++)for(int i=0;i<CW;i++)demand(vf_chunk(cx0+i,cz0+j,tiles+((size_t)j*CW+i)*VF_CHUNK),"read natural navigation chunks");
 for(int j=0;j<H;j++)for(int i=0;i<W;i++){
  int x=x0+i,z=z0+j,cx=floor16(x),cz=floor16(z),lx=x-cx*16,lz=z-cz*16;const uint8_t *b=tiles+((size_t)(cz-cz0)*CW+cx-cx0)*VF_CHUNK;
  int h=-1;for(int y=59;y>=1;y--){size_t k=(size_t)(y*16+lz)*16+lx;if(acceptable_ground(b[k])&&!b[k+256]&&!b[k+512]){h=y;break;}}
  height[j*W+i]=h;prev[j*W+i]=-1;
 }
 int start=(sz-z0)*W+sx-x0,tail=0,head=0,goal=-1;queue[tail++]=start;prev[start]=start;height[start]=(int)floor(s.y)-1;
 while(head<tail){int q=queue[head++],x=q%W,z=q/W;double d=hypot(x+x0-vx,z+z0-vz);
  if(d<=15){goal=q;break;}
  static const int dx[4]={1,-1,0,0},dz[4]={0,0,1,-1};
  for(int n=0;n<4;n++){int a=x+dx[n],b=z+dz[n],k=b*W+a;if(a<0||a>=W||b<0||b>=H||prev[k]>=0||height[k]<21||abs(height[k]-height[q])>1)continue;prev[k]=q;queue[tail++]=k;}
 }
 demand(goal>=0,"reachable natural walkable route to village");int count=0;for(int q=goal;q!=start;q=prev[q])queue[count++]=q;
 printf("Natural village walk route: %d cells to %d,%d\n",count,vx,vz);fflush(stdout);
 for(int i=count-1;i>=0;i--){int q=queue[i];step_to(x0+q%W+.5,z0+q/W+.5,"walk to village without teleport");}
 free(tiles);free(height);free(prev);free(queue);
 demand(hypot(s.x-vx-.5,s.z-vz-.5)<16,"arrive physically at village");idle(20);
 demand(s.landmark==1&&(s.discover&1),"discover real village and journal");int residents=0;for(int i=0;i<s.actor_count;i++)if(s.actors[i].type==8||s.actors[i].type==10||s.actors[i].type==11||s.actors[i].type==12)residents++;
 demand(residents>0,"village residents visible after arriving");printf("Village reached at %.2f %.2f %.2f, visible residents %d, settlement-discovery bit %d\n",s.x,s.y,s.z,residents,s.discover&1);fflush(stdout);
}
int main(int argc,char **argv){
 demand(argc==2,"unique ordinary base path");if(balanced_natural_main(argc,argv))return 1;unsigned previous=frames;
 char path[2048];assert(snprintf(path,sizeof path,"%s.6042",argv[1])>0);demand(vf_open_existing(path,msg),"reopen earned stone pick world");refresh();
 for(int x=2;x<=8;x++)step_to(x+.5,2.5,"walk down original staircase");
 int route[32][3],n=0;
 for(int x=9;x<=12;x++){route[n][0]=x;route[n][1]=20-(x-8);route[n++][2]=2;}
 for(int x=13;x<=18;x++){route[n][0]=x;route[n][1]=16;route[n++][2]=2;}
 for(int z=3;z<=9;z++){route[n][0]=18;route[n][1]=16;route[n++][2]=z;}
 int iron=0;
 for(int i=0;i<n;i++){
  int x=route[i][0],y=route[i][1],z=route[i][2];carve(x,y,z,i<4);
  if(z>=7&&at(19,16,z)==10){mine(19,16,z,10,slot("stone_pick"),"natural iron");idle(90);if(total("iron_ore")==iron){step_to(19.2,z+.5,"collect iron drops");idle(80);step_to(18.5,z+.5,"return iron pocket");}iron=total("iron_ore");}
 }
 idle(100);demand(total("iron_ore")>=3,"earned three natural iron ore");printf("Earned iron ore: %d\n",total("iron_ore"));fflush(stdout);
 for(int i=n-2;i>=0;i--)step_to(route[i][0]+.5,route[i][2]+.5,"return ore tunnel");
 for(int x=8;x>=1;x--)step_to(x+.5,2.5,"return to daylight on stairs");
 demand(s.market,"nearest village shown");int vx=s.market_x,vz=s.market_z;approach_village(vx,vz);
 demand(s.deaths==0&&total("iron_ore")>=3,"expedition no deaths");
 int found=s.discover;demand(vf_close(msg)&&vf_open_existing(path,msg),"save and reopen expedition");refresh();demand(s.discover==found&&total("stone_pick")==1&&total("iron_ore")>=3&&s.deaths==0,"expedition persists");
 printf("PASS: Balance ore mining, actual village walking and discovery, %u additional real input frames, zero deaths, no grants or teleports.\n",frames-previous);demand(vf_close(msg),"close expedition");return 0;
}
