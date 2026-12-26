#include "../eye-browser.inc"
#include <stdio.h>
#include <stdlib.h>
static int fixture(void *ctx,int x,int y,int z){
 static const int ids[]={45,55,28,46,50,16,42,59,67,33,35,80,81,85,116,72,68,15,14,24};
 int mode=*(int *)ctx;
 if(y==19)return 1;
 if((y==21&&z==9)||(y==20&&z==8)){if(abs(x)<=10)return x==10?3:ids[x+10];}
 if(y>=20&&y<=23&&z==20&&abs(x)<=20)return 3;
 if(mode==2&&y==24&&abs(x)<9&&abs(z)<16)return 3;
 return 0;
}
static uint32_t pixel[40000];
static float depth[40000];
int main(int argc,char **argv){
 if(argc!=2)return 2;
 int m=atoi(argv[1]);if(m<0||m>2)return 2;
 const EyeCamera c[]={{.5,20.01,.5,0,-.09,1.62,.04},{-4.2,20.03,4.2,.35,-.2,1.62,0},{1.7,20.03,2.2,-.14,-.09,1.62,0}};
 int cw[]={1280,640,360},ch[]={720,360,640};
 const EyeActor actors[]={{{2,20,6},EYE_SHEEP},{{-1,20,11},EYE_ZOMBIE},{{3,20,17},EYE_PLAYER},{{0,20,6},EYE_DROP}};
 EyeSettings s={.aspect=(double)cw[m]/ch[m],.day=m==0?.65:m==1?.38:.2,.fog={.3,.4,.5},.range=m==0?50:m==1?20:14,
 .fov=m==1?90:75,.held_torch=m==1,.target=1,.tx=0,.ty=21,.tz=9,.bobber=1,.biting=m==1,.bobpos={.4,20.9,5}};
 eye_view_size(cw[m],ch[m],m!=0,&s.w,&s.h);
 eye_draw((EyeWorld){fixture,&m},&c[m],&s,actors,4,pixel,depth);
 for(int i=0;i<s.w*s.h;i++){
  unsigned char rgba[]={pixel[i]>>16,pixel[i]>>8,pixel[i],pixel[i]>>24};
  fwrite(rgba,1,4,stdout);
 }
 return 0;
}
