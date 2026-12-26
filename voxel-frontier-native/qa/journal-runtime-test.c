#include "../solo.c"
#include <assert.h>

int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT]={0};
 assert(vf_open_parity_seed(argv[1],184763,msg));
 /* Synthetic, valid discoveries; no access to a real user's world. */
 Place a={100,110,27,GEOVILLAGE,1,1},b={-98,415,26,GEOOBS,1,1},c={-67,-80,28,NL_CAMP,1,1};
 Place initial[]={a,b,c};
 memcpy(explored_marks,initial,sizeof(initial));explored_count=3;
 assert(!vf_action(VA_ROUTE_RETURN,"village:100:27:110",0,0,msg));
 strcpy(p.bag[14].id,"survey_compass");p.bag[14].count=1;
 assert(!vf_action(VA_ROUTE_RETURN,"village:100:27:111",0,0,msg));
 assert(vf_action(VA_ROUTE_RETURN,"village:100:27:110",0,0,msg));
 VFState s;vf_state(&s);
 assert(s.route_history==3&&s.journal[0].x==100&&s.journal[1].z==415&&s.journal[2].kind==3);
 assert(s.route_kind==1&&s.route_x==100&&s.route_y==27&&s.route_z==110);
 assert(vf_close(msg)&&vf_open_existing(argv[1],msg));
 vf_state(&s);assert(s.route_history==3&&s.route_kind==1&&s.route_y==27);
 assert(vf_action(VA_ROUTE_RETURN,"station:-98:26:415",0,0,msg));
 assert(same_place(route,b));
 p.x=-97.5;p.y=27;p.z=415.5;route_tick();
 assert(!route.valid&&explored_count==3);
 assert(vf_close(msg));
 puts("Journal action: old marks preserved, explicit oldest and middle IDs, compass guard, migration-safe reload and no duplicate on arrival.");
}
