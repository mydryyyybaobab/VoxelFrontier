#include "../net.c"
#include <assert.h>

int main(void){
 assert(SDL_Init(SDL_INIT_TIMER)==0);lock=SDL_CreateMutex();assert(lock);
 static const char json[]=
  "{\"self\":{\"pos\":{\"x\":2,\"y\":28,\"z\":5},"
  "\"survey\":{\"kind\":\"village\",\"x\":100,\"y\":27,\"z\":110},"
  "\"surveyLog\":[{\"kind\":\"village\",\"x\":100,\"y\":27,\"z\":110},"
  "{\"kind\":\"station\",\"x\":-98,\"y\":26,\"z\":415},"
  "{\"kind\":\"camp\",\"x\":-67,\"y\":28,\"z\":-80},"
  "{\"kind\":\"camp\",\"x\":0,\"y\":28,\"z\":2048},"
  "{\"kind\":\"village\",\"x\":10,\"y\":2.5,\"z\":0}]},\"players\":[]}";
 Tok toks[512];Reader r={json,toks,0,0};
 assert(value(&r,0)==0);parse_snapshot(&r,SDL_GetTicks64());
 assert(view.route_history==3&&view.journal[0].kind==1&&view.journal[1].z==415&&view.journal[2].y==28);
 assert(view.route_kind==1&&view.route_y==27&&!strcmp(view.route_return_id,"camp:-67:28:-80"));
 joined=1;char msg[VF_TEXT]={0};
 assert(vn_action(VA_ROUTE_RETURN,"village:100:27:110",0,0,msg)&&pending&&!strcmp(op_id,"village:100:27:110"));
 SDL_DestroyMutex(lock);SDL_Quit();
 puts("Journal wire: 3 marks parsed, invalid ones rejected, oldest ID queued unchanged.");
}
