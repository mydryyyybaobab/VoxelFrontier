#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "../net.h"
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(int argc,char **argv){
 if((argc!=2&&argc!=3)||SDL_Init(SDL_INIT_TIMER)!=0)return 2;
 char msg[VF_TEXT],line[512];
 if(!vn_start_named(argc==3?argv[2]:"LOCALFIXTURE01",argv[1],"NativeQA",NULL,msg))return 3;
 int r=0;for(int i=0;i<360&&!(r=vn_ready(msg));i++)SDL_Delay(30);
 if(r!=1){fprintf(stderr,"Native join failed: %s\n",msg);vn_stop();return 4;}
 puts("ready");fflush(stdout);
 VFInput q={0};
 while(fgets(line,sizeof(line),stdin)){
  if(!strcmp(line,"quit\n"))break;
  if(!strcmp(line,"fixture-token\n")){
   /* Only the app's synthetic local fixture can start this QA-only driver. */
   char token[49];puts(vn_profile(token)?token:"-");
  }else if(!strcmp(line,"state\n")){
   VFState s;VNMotion m;vn_frame(&s,&m);
   unsigned cobble=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(s.bag[i].id,"cobble"))cobble+=(unsigned)s.bag[i].count;
   float ax=-9999,az=-9999;for(int i=0;i<s.actor_count;i++)if(s.actors[i].type==6){ax=s.actors[i].x;az=s.actors[i].z;break;}
   printf("{\"ax\":%.9f,\"az\":%.9f,\"x\":%.9f,\"y\":%.9f,\"z\":%.9f,\"progress\":%.9f,\"actor_count\":%d,\"ack\":%llu,\"rtt\":%llu,\"cobble\":%u}\n",
    ax,az,s.x,s.y,s.z,s.progress,s.actor_count,(unsigned long long)m.ack,(unsigned long long)m.rtt_ms,cobble);
  }else if(!strcmp(line,"journal\n")){
   VFState s;vn_state(&s);
   printf("{\"kind\":%d,\"x\":%d,\"y\":%d,\"z\":%d,\"count\":%d,\"marks\":[",
          s.route_kind,s.route_x,s.route_y,s.route_z,s.route_history);
   for(int i=0;i<s.route_history;i++){
    VFJournalMark m=s.journal[i];printf("%s\"%s:%d:%d:%d\"",i?",":"",vf_journal_kind(m.kind),m.x,m.y,m.z);
   }
   int compass=-1;for(int i=0;i<9;i++)if(s.bag[i].count&&!strcmp(s.bag[i].id,"survey_compass"))compass=i;
   printf("],\"players\":%d,\"pvp\":%d,\"compass\":%d}\n",s.player_count,s.pvp,compass);
  }else if(!strncmp(line,"action ",7)){
   int slot,kind;char id[48]={0};
   int n=sscanf(line+7,"%d %d %47s",&kind,&slot,id);
   if(n<2||(kind!=VA_USE&&kind!=VA_ROUTE_RETURN&&kind!=VA_PVP))break;
   puts(vn_action(kind,n==3?id:NULL,slot,0,msg)?"ok":msg);
  }else if(!strcmp(line,"event\n")){
   puts(vn_event(msg)?msg:"-");
  }else if(!strncmp(line,"input ",6)){
   if(sscanf(line+6,"%f %f %f %f %d",&q.forward,&q.strafe,&q.yaw,&q.pitch,&q.attack)!=5)break;
   vn_input(&q);puts("ok");
  }else if(!strncmp(line,"chunk ",6)){
   int x,y,z;if(sscanf(line+6,"%d %d %d",&x,&y,&z)!=3||x<0||y<0||y>=64||z<0)break;
   uint8_t a[VF_CHUNK];int ok=vn_chunk(x/16,z/16,a);
   printf("%d\n",ok?a[(y*16+z%16)*16+x%16]:-1);
  }else break;
  fflush(stdout);
 }
 vn_stop();SDL_Quit();return 0;
}
