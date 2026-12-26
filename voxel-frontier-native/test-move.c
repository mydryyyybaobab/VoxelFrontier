#include "vf_bridge.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "move-predict.inc"
static int wall,door;
static int terrain(int x,int y,int z){
 if(y<0||x<-8||x>=8||z<-8||z>=8)return -1;
 if(y==0)return 3;
 if(wall&&z==4&&y<=2)return 3;
 if(door&&z==2&&x==0&&y<=2)return door;
 return 0;
}
int main(void){
 VFMovePose start={.x=.5,.y=1,.z=.5,.ground=1};
 VFInput go={.forward=1},off={0};
 VFMovePredictor m={0};
 for(int i=1;i<=8;i++)mp_reconcile(&m,terrain,start,(uint64_t)i,0,0,1,1,0,950,20);
 for(int k=1;k<=65;k++)mp_advance(&m,terrain,go,1./60.,k*1000./60);
 assert(m.pose.z>3.5&&m.pose.z<5.5&&m.anchor.z==.5);
 double z=m.pose.z;
 for(int k=66;k<=72;k++)mp_advance(&m,terrain,off,1./60.,k*1000./60);
 assert(m.pose.z==z); /* release should neither drift nor instantly rubber-band */
 for(int k=73;k<=180;k++)mp_advance(&m,terrain,go,1./60.,k*1000./60);
 assert(fabs(m.pose.z-start.z)<.01); /* stale tick disables speculation */
 m=(VFMovePredictor){0};wall=1;
 mp_reconcile(&m,terrain,start,1,4,0,1,1,0,1100,20);
 for(int k=1;k<=105;k++)mp_advance(&m,terrain,go,1./60.,k*1000./60.);
 assert(m.pose.z>2.0&&m.pose.z<3.718&&m.anchor.z==.5);
 wall=0;door=46;
 m=(VFMovePredictor){0};mp_reconcile(&m,terrain,start,1,4,0,1,1,0,1100,20);
 for(int k=1;k<=70;k++)mp_advance(&m,terrain,go,1./60.,k*1000./60.);
 assert(m.pose.z>1.5&&m.pose.z<1.77);
 VFMovePose returned=start;returned.z=-2.5;
 mp_reconcile(&m,terrain,returned,2,1,0,1,1,1200,900,20);
 assert(m.pose.z==-2.5&&m.ack==1);
 returned.z=-3.5;
 mp_reconcile(&m,terrain,returned,3,2,1,1,1,1300,900,20);
 assert(m.pose.z==-3.5);
 VFMovePose edge=start;edge.z=7.55;
 m=(VFMovePredictor){0};mp_reconcile(&m,terrain,edge,1,0,0,1,1,0,1100,20);door=0;
 for(int k=1;k<=120;k++)mp_advance(&m,terrain,go,1./60.,k*1000./60.);
 assert(m.pose.z>=7.55&&m.pose.z<7.715);
 puts("OK: render-only lead at 950ms, immediate release without drift, stale reset, wall/thin door, missing chunk, ack rollback and hard reset.");
}
