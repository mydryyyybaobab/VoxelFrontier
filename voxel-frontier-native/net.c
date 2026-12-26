/* C co-op client; HTTPS is platform-provided. No authoring positions or blocks. */
#include <SDL.h>
#include <SDL_thread.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "net.h"
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#elif defined(__ANDROID__)
#include <jni.h>
#else
#include <curl/curl.h>
#endif
#define REPLY_MAX 1048576
#define REPLY_CHUNK 65536
#define REPLY_MOTION 8192
typedef struct { char *str; size_t len,cap; } Res;
typedef struct { unsigned start,end,next; } Tok;
typedef struct { const char *s; Tok *t; unsigned p,n; } Reader;
typedef struct { int used,x,z,ready; uint32_t touched; uint64_t rev; uint8_t bytes[VF_CHUNK]; } RemoteChunk;
enum { REMOTE_CHUNKS=128 };
static RemoteChunk chunks[REMOTE_CHUNKS];
static SDL_mutex *lock;
enum { MOTION_LANES=10,MOTION_PERIOD_MS=140 };
static SDL_Thread *control,*terrain,*motion_workers[MOTION_LANES];
static VFState view;
static VNMotion view_motion;
static int view_hard_pending;
typedef struct { char id[64]; float x,z; double when,walk_until; } ActorHistory;
static ActorHistory actor_prev[VF_ACTORS]; /* only touched by the snapshot worker */
static VFInput input;
static uint64_t ui_serial,ui_ack;
static int run,joined,pending,op,op_from,op_to;
static int probe_only,relay_phase,control_done;
static int jump_pending,attack_pending,streamed,recovering,inflight,motion_was_active;
static uint64_t move_sequence,chat_since;
static uint64_t motion_sent_ms,motion_stop_seq;
static VFInput motion_sent_input;
static char outgoing_chat[VF_CHAT_TEXT];
static VFChat chat_history[VF_CHAT_HISTORY];
static int chat_history_count;
#if !defined(_WIN32) && !defined(__ANDROID__)
static _Thread_local CURL *easy;
static void transport_cleanup(void){if(easy){curl_easy_cleanup(easy);easy=NULL;}}
#else
static void transport_cleanup(void){}
#endif
static char op_id[48],note[VF_TEXT],error_text[VF_TEXT],origin[128],invite_key[48],session[49],display_name[65],previous_profile[49];
static uint64_t since_rev;
static int send_http(const char *endpoint,const char *body,int auth,Res *out,int timeout){
 if(!out||!out->str||out->cap<4||out->cap>REPLY_MAX)return 0;
 int code=0;out->len=0;out->str[0]=0;
#if defined(_WIN32)
 wchar_t url[300],head[220],host[128]={0},route[150]={0};
 char full[300],h[220];snprintf(full,sizeof(full),"%s%s",origin,endpoint);
 if(!MultiByteToWideChar(CP_UTF8,0,full,-1,url,300))return 0;
 URL_COMPONENTS c={0};c.dwStructSize=sizeof(c);c.lpszHostName=host;c.dwHostNameLength=128;c.lpszUrlPath=route;c.dwUrlPathLength=150;
 wchar_t extra[80]={0};c.lpszExtraInfo=extra;c.dwExtraInfoLength=80;
 if(!WinHttpCrackUrl(url,0,0,&c))return 0;
 wchar_t path[240];if(swprintf(path,240,L"%ls%ls",route,extra)<0)return 0;
 int loopback=!strncmp(origin,"http://127.0.0.1:",17);
 HINTERNET w=WinHttpOpen(L"VoxelFrontier-Native/0.1",loopback?WINHTTP_ACCESS_TYPE_NO_PROXY:WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,NULL,NULL,0);
 if(!w)return 0;
 if(!WinHttpSetTimeouts(w,timeout,timeout,timeout,timeout)){WinHttpCloseHandle(w);return 0;}
 HINTERNET con=WinHttpConnect(w,host,c.nPort,0);
 HINTERNET req=con?WinHttpOpenRequest(con,body?L"POST":L"GET",path,NULL,NULL,NULL,c.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):NULL;
 if(req){
  DWORD no_redirect=WINHTTP_DISABLE_REDIRECTS;
  int configured=WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&no_redirect,sizeof(no_redirect))!=0;
  snprintf(h,sizeof(h),"%s%s%s%s",body?"Content-Type: application/json\r\n":"",auth?"Authorization: Bearer ":"",auth?session:"",auth?"\r\n":"");
  configured=configured&&MultiByteToWideChar(CP_UTF8,0,h,-1,head,220)>0;
  DWORD n=body?(DWORD)strlen(body):0;
  if(configured&&WinHttpSendRequest(req,head,(DWORD)-1,(LPVOID)body,n,n,0)&&WinHttpReceiveResponse(req,NULL)){
   DWORD status=0,sz=sizeof(status),read_count;
   if(WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&sz,NULL)){
    code=(int)status;
    for(;;){
     DWORD avail=(DWORD)(out->cap-1-out->len);if(!avail){code=0;break;}
     if(!WinHttpReadData(req,out->str+out->len,avail,&read_count)){code=0;break;}
     if(!read_count)break;
     out->len+=read_count;
    }
   }
  }
  WinHttpCloseHandle(req);
 }
 if(con)WinHttpCloseHandle(con);
 WinHttpCloseHandle(w);
#elif defined(__ANDROID__)
 JNIEnv *env=SDL_AndroidGetJNIEnv();
 if(!env)return 0;
 jobject activity=SDL_AndroidGetActivity();
 if(!activity)return 0;
 jclass clazz=(*env)->GetObjectClass(env,activity);
 jmethodID fn=(*env)->GetMethodID(env,clazz,"frontierRequest","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;I)[B");
 if(fn){
  char full[300];snprintf(full,sizeof(full),"%s%s",origin,endpoint);
  jstring u=(*env)->NewStringUTF(env,full),b=body?(*env)->NewStringUTF(env,body):NULL,a=auth?(*env)->NewStringUTF(env,session):NULL;
  jbyteArray raw=(jbyteArray)(*env)->CallObjectMethod(env,activity,fn,u,b,a,(jint)timeout);
  if(raw&&!(*env)->ExceptionCheck(env)){
   jsize n=(*env)->GetArrayLength(env,raw);
   if(n>=3&&(size_t)n<out->cap){(*env)->GetByteArrayRegion(env,raw,0,n,(jbyte *)out->str);code=100*(out->str[0]-'0')+10*(out->str[1]-'0')+out->str[2]-'0';
    out->len=(size_t)n-3;memmove(out->str,out->str+3,out->len);}
  }
  if(raw)(*env)->DeleteLocalRef(env,raw);
  if(u)(*env)->DeleteLocalRef(env,u);
  if(b)(*env)->DeleteLocalRef(env,b);
  if(a)(*env)->DeleteLocalRef(env,a);
 }
 if((*env)->ExceptionCheck(env))(*env)->ExceptionClear(env);
 (*env)->DeleteLocalRef(env,clazz);(*env)->DeleteLocalRef(env,activity);
#else
 extern size_t vn_write(char *,size_t,size_t,void *);
 if(!easy)easy=curl_easy_init();
 CURL *c=easy;if(!c)return 0;
 curl_easy_reset(c);
 char full[300],auth_value[85];snprintf(full,sizeof(full),"%s%s",origin,endpoint);
 struct curl_slist *h=NULL;
 int loopback=!strncmp(origin,"http://127.0.0.1:",17);
#define VF_CURL_SET(opt,val) do{if(curl_easy_setopt(c,(opt),(val))!=CURLE_OK)goto curl_done;}while(0)
 if(body){
  h=curl_slist_append(h,"Content-Type: application/json");if(!h)goto curl_done;
  VF_CURL_SET(CURLOPT_POSTFIELDS,body);
 }
 if(auth){
  snprintf(auth_value,sizeof(auth_value),"Authorization: Bearer %s",session);
  struct curl_slist *next=curl_slist_append(h,auth_value);if(!next)goto curl_done;h=next;
 }
 VF_CURL_SET(CURLOPT_HTTPHEADER,h);
 VF_CURL_SET(CURLOPT_URL,full);
 VF_CURL_SET(CURLOPT_TIMEOUT_MS,(long)timeout);
 VF_CURL_SET(CURLOPT_CONNECTTIMEOUT_MS,(long)timeout);
 VF_CURL_SET(CURLOPT_NOSIGNAL,1L);
 VF_CURL_SET(CURLOPT_FOLLOWLOCATION,0L);
 VF_CURL_SET(CURLOPT_SSL_VERIFYPEER,1L);
 VF_CURL_SET(CURLOPT_SSL_VERIFYHOST,2L);
#if LIBCURL_VERSION_NUM >= 0x075500
 VF_CURL_SET(CURLOPT_PROTOCOLS_STR,loopback?"http":"https");
#else
 VF_CURL_SET(CURLOPT_PROTOCOLS,loopback?(long)CURLPROTO_HTTP:(long)CURLPROTO_HTTPS);
#endif
 if(loopback)VF_CURL_SET(CURLOPT_NOPROXY,"*");
 VF_CURL_SET(CURLOPT_WRITEFUNCTION,vn_write);
 VF_CURL_SET(CURLOPT_WRITEDATA,out);
 long status=0;if(curl_easy_perform(c)==CURLE_OK)curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
 code=(int)status;
curl_done:
 curl_slist_free_all(h);
#undef VF_CURL_SET
#endif
 if(code&&memchr(out->str,0,out->len))code=0;
 out->str[out->len]=0;return code;
}
#if !defined(_WIN32) && !defined(__ANDROID__)
size_t vn_write(char *s,size_t size,size_t n,void *ctx){
 Res *r=ctx;if(r->len>=r->cap||(n&&size>(r->cap-r->len-1)/n))return 0;
 memcpy(r->str+r->len,s,size*n);r->len+=size*n;return size*n;
}
#endif
static void spaces(Reader *r){while(r->s[r->p]&&isspace((unsigned char)r->s[r->p]))r->p++;}
static int json_atom(const char *s,const char *end){
 size_t n=(size_t)(end-s);
 if((n==4&&(!memcmp(s,"true",4)||!memcmp(s,"null",4)))||(n==5&&!memcmp(s,"false",5)))return 1;
 if(s<end&&*s=='-')s++;
 if(s==end)return 0;
 if(*s=='0')s++;
 else if(*s>='1'&&*s<='9'){do{s++;}while(s<end&&*s>='0'&&*s<='9');}
 else return 0;
 if(s<end&&*s=='.'){
  s++;const char *start=s;while(s<end&&*s>='0'&&*s<='9')s++;
  if(s==start)return 0;
 }
 if(s<end&&(*s=='e'||*s=='E')){
  s++;if(s<end&&(*s=='-'||*s=='+'))s++;
  const char *start=s;while(s<end&&*s>='0'&&*s<='9')s++;
  if(s==start)return 0;
 }
 return s==end;
}
static int value(Reader *r,int depth){
 spaces(r);if(depth>32||r->n>=16000||!r->s[r->p])return -1;
 unsigned i=r->n++;Tok *k=&r->t[i];k->start=r->p;
 char c=r->s[r->p++];
 if(c=='{'||c=='['){
  char end=c=='{'?'}':']';spaces(r);
  if(r->s[r->p]!=end)for(;;){
   if(c=='{'){
    if(r->s[r->p]!='"'||value(r,depth+1)<0)return -1;
    spaces(r);if(r->s[r->p]!=':')return -1;r->p++;
   }
   if(value(r,depth+1)<0)return -1;
   spaces(r);if(r->s[r->p]==end)break;
   if(r->s[r->p]!=',')return -1;
   r->p++;spaces(r);
  }
  r->p++;
 }else if(c=='"'){
  while(r->s[r->p]&&r->s[r->p]!='"'){
   if((unsigned char)r->s[r->p]<32)return -1;
   if(r->s[r->p]=='\\'){
    r->p++;char e=r->s[r->p];if(!e||!strchr("\"\\/bfnrtu",e))return -1;
    if(e=='u')for(int q=0;q<4;q++){
     r->p++;if(!isxdigit((unsigned char)r->s[r->p]))return -1;
    }
   }
   r->p++;
  }
  if(r->s[r->p]!='"')return -1;
  r->p++;
 }else {
  while(r->s[r->p]&&strchr(",]} \r\n\t",r->s[r->p])==NULL)r->p++;
  if(!json_atom(r->s+k->start,r->s+r->p))return -1;
 }
 k->end=r->p;k->next=r->n;return (int)i;
}
static int root_json(Reader *r){
 r->p=r->n=0;
 if(value(r,0)!=0||r->s[r->t[0].start]!='{')return 0;
 spaces(r);return r->s[r->p]==0;
}
static int eq(Reader *r,int i,const char *s){
 if(i<0||r->s[r->t[i].start]!='"')return 0;
 return r->t[i].end-r->t[i].start==strlen(s)+2&&!memcmp(r->s+r->t[i].start+1,s,strlen(s));
}
static int field(Reader *r,int i,const char *key2){
 if(i<0||r->s[r->t[i].start]!='{')return -1;
 for(unsigned j=(unsigned)i+1;j+1<r->t[i].next;j=r->t[j+1].next)if(eq(r,(int)j,key2))return (int)j+1;
 return -1;
}
static double num(Reader *r,int i,double fallback){
 if(i<0)return fallback;
 const char *s=r->s+r->t[i].start;char *end=NULL;double x=strtod(s,&end);
 return end==s+r->t[i].end-r->t[i].start&&isfinite(x)?x:fallback;
}
static double nkey(Reader *r,int i,const char *k){return num(r,field(r,i,k),0);}
static int boolean(Reader *r,int i){return i>=0&&r->t[i].end-r->t[i].start==4&&!memcmp(r->s+r->t[i].start,"true",4);}
static int intsafe(double d,int lo,int hi,int def){return d>=lo&&d<=hi?(int)d:def;}
static uint64_t revision(Reader *r,int i,const char *k){double v=nkey(r,i,k);return v>=0&&v<9007199254740992.0?(uint64_t)v:0;}
static uint32_t net_hex4(const char *p){
 uint32_t v=0;
 for(int i=0;i<4;i++){unsigned char c=(unsigned char)p[i];unsigned h=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c-'A'+10;v=(v<<4)|h;}
 return v;
}
static size_t net_put_utf8(char *dst,size_t cap,uint32_t v){
 if(v<32||(v>=127&&v<=159))return 0;
 size_t n=v<0x80?1:v<0x800?2:v<0x10000?3:4;if(n>cap)return 0;
 if(n==1)dst[0]=(char)v;
 else if(n==2){dst[0]=(char)(0xc0|(v>>6));dst[1]=(char)(0x80|(v&63));}
 else if(n==3){dst[0]=(char)(0xe0|(v>>12));dst[1]=(char)(0x80|((v>>6)&63));dst[2]=(char)(0x80|(v&63));}
 else{dst[0]=(char)(0xf0|(v>>18));dst[1]=(char)(0x80|((v>>12)&63));dst[2]=(char)(0x80|((v>>6)&63));dst[3]=(char)(0x80|(v&63));}
 return n;
}
static void str(Reader *r,int i,char *out,size_t cap){
 if(!cap)return;
 out[0]=0;if(i<0||r->s[r->t[i].start]!='"')return;
 const char *p=r->s+r->t[i].start+1,*end=r->s+r->t[i].end-1;
 size_t n=0;
 while(p<end&&n+1<cap){
  uint32_t v=0;
  if(*p==92&&p+1<end){
   p++;char c=*p++;
   if(c=='u'&&end-p>=4){
    v=net_hex4(p);p+=4;
    if(v>=0xd800&&v<=0xdbff&&end-p>=6&&p[0]==92&&p[1]=='u'){
     uint32_t lo=net_hex4(p+2);if(lo>=0xdc00&&lo<=0xdfff){v=0x10000+((v-0xd800)<<10)+lo-0xdc00;p+=6;}
    }
    if(v>=0xd800&&v<=0xdfff)v=0xfffd;
   }else if(c=='b'||c=='f'||c=='n'||c=='r'||c=='t')v=' ';
   else v=(unsigned char)c;
  }else{
   size_t w=vf_utf8_step((const unsigned char *)p,(size_t)(end-p),&v);
   if(!w){p++;v=0xfffd;}else p+=w;
  }
  if(v<32||(v>=127&&v<=159))continue;
  size_t written=net_put_utf8(out+n,cap-n-1,v);
  if(!written)break;
  n+=written;
 }
 out[n]=0;
}
static int hex_session(const char *s){if(strlen(s)!=48)return 0;for(int i=0;i<48;i++)if(!isxdigit((unsigned char)s[i]))return 0;return 1;}
static const char digits[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int bytes(Reader *r,int i,uint8_t *d){
 if(i<0||r->s[r->t[i].start]!='"')return 0;
 const char *p=r->s+r->t[i].start+1;unsigned sz=r->t[i].end-r->t[i].start-2;
 if(sz!=((VF_CHUNK+2)/3)*4||p[sz-1]!='='||p[sz-2]!='=')return 0;
 uint32_t bits=0;int nbits=0,n=0;
 for(unsigned j=0;j<sz-2;j++){
  if(!p[j])return 0;
  const char *v=strchr(digits,p[j]);if(!v)return 0;bits=(bits<<6)|(uint32_t)(v-digits);nbits+=6;
  if(nbits>=8){nbits-=8;if(n>=VF_CHUNK)return 0;d[n++]=(uint8_t)(bits>>nbits);}
 }
 return n==VF_CHUNK&&nbits==4&&(bits&15u)==0;
}
static int current(void){SDL_LockMutex(lock);int r=run;SDL_UnlockMutex(lock);return r;}
static void set_relay_phase(int p){SDL_LockMutex(lock);relay_phase=p;SDL_UnlockMutex(lock);}
static int public_relay_phase(Reader *r){
 if(!root_json(r))return VN_RELAY_UNKNOWN;
 int f=field(r,0,"phase");
 if(eq(r,f,"online"))return VN_RELAY_ONLINE;
 if(eq(r,f,"electing"))return VN_RELAY_ELECTING;
 if(eq(r,f,"offline"))return VN_RELAY_OFFLINE;
 return VN_RELAY_UNKNOWN;
}
static int relay_error_phase(Reader *r){
 int f=field(r,0,"code");
 if(eq(r,f,"host_waiting"))return VN_RELAY_ELECTING;
 if(eq(r,f,"host_offline"))return VN_RELAY_OFFLINE;
 return VN_RELAY_UNKNOWN;
}
static void net_stack(Reader *r,int i,VFStack *s){
 str(r,field(r,i,"id"),s->id,sizeof(s->id));
 s->count=intsafe(nkey(r,i,"n"),0,65535,0);
 s->durability=intsafe(nkey(r,i,"dur"),0,65535,0);
}
static void net_station(Reader *r,int st,VFState *s){
 int kind=field(r,st,"kind");s->station=VS_NONE;s->storage_count=0;s->workbench=0;
 memset(s->storage,0,sizeof(s->storage));s->kiln_burn=s->kiln_progress=0;
 if(eq(r,kind,"workbench")){s->station=VS_BENCH;s->workbench=1;}
 if(eq(r,kind,"chest")){
  s->station=VS_CHEST;s->storage_count=27;
  int q=field(r,st,"chest"),k=0;
  if(q>=0)for(unsigned i=(unsigned)q+1;i<r->t[q].next&&k<27;i=r->t[i].next,k++)net_stack(r,(int)i,s->storage+k);
 }
 if(eq(r,kind,"trade"))s->station=VS_TRADE;
 if(eq(r,kind,"furnace")){
  s->station=VS_KILN;s->storage_count=3;
  int q=field(r,st,"kiln");const char *names[]={"input","fuel","output"};
  for(int i=0;i<3;i++)net_stack(r,field(r,q,names[i]),s->storage+i);
  s->kiln_burn=nkey(r,q,"burn");s->kiln_progress=nkey(r,q,"progress");
 }
}
/* Keep these snapshot sprite IDs in sync with the client palette. The
   Go protocol intentionally does not expose resident trade professions. */
static int snapshot_mob(Reader *r,int kind){
 if(eq(r,kind,"pig"))return 2;
 if(eq(r,kind,"sheep")||eq(r,kind,"chicken"))return 3;
 if(eq(r,kind,"cow"))return 4;
 if(eq(r,kind,"ember_sentry"))return 13;
 if(eq(r,kind,"basalt_knight"))return 14;
 if(eq(r,kind,"kiln_warden"))return 15;
 if(eq(r,kind,"bone_archer"))return 16;
 return 1;
}
static int field_is(Reader *r,int i,char kind){return i>=0&&r->s[r->t[i].start]==kind;}
static int field_int(Reader *r,int parent,const char *key,int lower,int upper,int fallback){
 double n=num(r,field(r,parent,key),-1);
 return n>=lower&&n<=upper&&n==floor(n)?(int)n:fallback;
}
static int net_field_card(Reader *r,int i,int active,VFFieldCard *out){
 if(!field_is(r,i,'{'))return 0;
 int id=field(r,i,"id");VFFieldCard card={0};
 for(int k=1;k<=VF_F_GARDEN;k++)if(eq(r,id,vf_field_id(k))){card.id=k;break;}
 if(!card.id||(card.goal=field_int(r,i,"goal",1,32,0))==0)return 0;
 if(active&&(card.count=field_int(r,i,"count",0,card.goal,-1))<0)return 0;
 int supply=field(r,i,"supply");
 if(field_is(r,supply,'{')){
  int it=field(r,supply,"id");
  card.supply=eq(r,it,"torch")?VF_FS_TORCH:eq(r,it,"bread")?VF_FS_BREAD:eq(r,it,"bandage")?VF_FS_BANDAGE:VF_FS_NONE;
  card.supply_count=field_int(r,supply,"n",1,64,0);
  if(!card.supply_count)card.supply=VF_FS_NONE;
 }
 *out=card;return 1;
}
static VFField net_field(Reader *r,int i){
 VFField f={0};
 if(!field_is(r,i,'{'))return f;
 int board=field(r,i,"board"),active=field(r,i,"active");
 int claimed=field(r,i,"claimed");
 if(!field_is(r,board,'[')||!(field_is(r,claimed,'t')||field_is(r,claimed,'f')))return f;
 f.day=field_int(r,i,"day",1,1000000001,0);f.marks=field_int(r,i,"marks",0,99999,-1);
 if(!f.day||f.marks<0)return (VFField){0};
 int n=0;
 for(unsigned k=(unsigned)board+1;k<r->t[board].next;k=r->t[k].next){
  if(n==3||!net_field_card(r,(int)k,0,f.board+n))return (VFField){0};
  for(int j=0;j<n;j++)if(f.board[n].id==f.board[j].id)return (VFField){0};
  n++;
 }
 if(n!=3||(active>=0&&!field_is(r,active,'n')&&!net_field_card(r,active,1,&f.active)))return (VFField){0};
 f.available=1;f.rev=revision(r,i,"rev");f.claimed=boolean(r,claimed);return f;
}
static VFQuest net_quest(Reader *r,int i){
 VFQuest q={0};
 if(!field_is(r,i,'{')||!boolean(r,field(r,i,"available")))return q;
 q.day=field_int(r,i,"day",1,1000000001,0);q.completed=field_int(r,i,"completed",0,99999,-1);
 q.offer=field_int(r,i,"offer",0,12,-1);q.active=field_int(r,i,"active",0,12,-1);
 q.x=field_int(r,i,"x",-2048,2047,2048);q.z=field_int(r,i,"z",-2048,2047,2048);
 int claimed=field(r,i,"claimed"),here=field(r,i,"returnHere");
 if(!(field_is(r,claimed,'t')||field_is(r,claimed,'f'))||!(field_is(r,here,'t')||field_is(r,here,'f')))return (VFQuest){0};
 q.claimed=boolean(r,claimed);q.return_here=boolean(r,here);
 VFQuestDef a=vf_quest_def(q.active),o=vf_quest_def(q.offer);
 q.progress=field_int(r,i,"progress",0,a.goal,-1);
 if(!q.day||q.completed<0||q.offer<0||q.active<0||q.progress<0||q.x==2048||q.z==2048||
  (q.offer&&!o.goal)||(q.active&&!a.goal)||(!q.active&&(q.x||q.z||q.return_here))||
  (q.return_here&&q.offer!=q.active))return (VFQuest){0};
 q.available=1;return q;
}
static int field_newer(const VFField *next,const VFField *previous){
 return !previous->available|| (next->available&&next->day>=previous->day&&next->rev>=previous->rev);
}
static int net_scene_points(Reader *r,int list,VFScenePos *out){
 int n=0;if(!field_is(r,list,'['))return 0;
 for(unsigned i=(unsigned)list+1;i<r->t[list].next&&n<VF_SCENE_PROPS;i=r->t[i].next){
  if(!field_is(r,(int)i,'{'))continue;
  double x=num(r,field(r,(int)i,"x"),NAN),y=num(r,field(r,(int)i,"y"),NAN),z=num(r,field(r,(int)i,"z"),NAN);
  if(!isfinite(x)||!isfinite(y)||!isfinite(z)||floor(x)!=x||floor(y)!=y||floor(z)!=z||fabs(x)>65536||y<0||y>=64||fabs(z)>65536)continue;
  int duplicate=0;for(int k=0;k<n;k++)if(out[k].x==(int)x&&out[k].y==(int)y&&out[k].z==(int)z)duplicate=1;
  if(!duplicate)out[n++]=(VFScenePos){(int)x,(int)y,(int)z};
 }
 return n;
}
static void parse_snapshot(Reader *r,uint64_t asked){
 int a=field(r,0,"self"), pos=field(r,a,"pos");
 if(a<0||pos<0)return;
 VFState s={0};
 s.x=nkey(r,pos,"x");s.y=nkey(r,pos,"y");s.z=nkey(r,pos,"z");
 if(fabs(s.x)>64000||fabs(s.z)>64000||fabs(s.y)>64000)return;
 s.eye=boolean(r,field(r,a,"crouching"))?1.27:1.62;
 s.afk=boolean(r,field(r,a,"afk"));s.bandage_wait=fmin(120,fmax(0,nkey(r,a,"bandageWait")));
 s.pvp=boolean(r,field(r,a,"pvp"));
 s.player_count=field_int(r,0,"playerCount",0,100000,0);
 int roster=field(r,0,"roster");
 if(field_is(r,roster,'['))for(unsigned i=(unsigned)roster+1;i<r->t[roster].next&&s.roster_count<VF_ROSTER;i=r->t[i].next){
  if(!field_is(r,(int)i,'{'))continue;
  VFRoster *row=&s.roster[s.roster_count];
  str(r,field(r,(int)i,"name"),row->name,sizeof(row->name));
  if(!row->name[0])continue;
  row->depths=eq(r,field(r,(int)i,"realm"),"depths");
  s.roster_count++;
 }
 int survival_obj=field(r,a,"survival");
 if(survival_obj>=0){
  const char *flags[]={"wood","bench","pick","fire","iron"};
  for(int i=0;i<5;i++)if(boolean(r,field(r,survival_obj,flags[i])))s.survival_flags|=1u<<i;
  s.deaths=field_int(r,survival_obj,"deaths",0,2147483647,0);
  s.sheltered=boolean(r,field(r,survival_obj,"sheltered"));
 }
 int depth_obj=field(r,a,"depths");
 if(depth_obj>=0){
  const char *keys[]={"visited","fortressDiscovered","wardenReady","wardenDefeated","rewardClaimed"};
  for(int i=0;i<5;i++)if(boolean(r,field(r,depth_obj,keys[i])))s.depth_progress|=1u<<i;
 }
 if(boolean(r,field(r,0,"depthsLegacy")))s.depth_progress|=32u;
 s.depth_prize=(s.depth_progress&16u)!=0;
 s.depth_wins=(s.depth_progress&8u)?7:0;
 s.hit_seq=revision(r,a,"hitSeq");s.strike_seq=revision(r,a,"strikeSeq");
 double hit_damage=nkey(r,a,"hitDamage"),strike_damage=nkey(r,a,"strikeDamage");
 if(hit_damage>0&&hit_damage<=256)s.hit_damage=hit_damage;
 if(strike_damage>0&&strike_damage<=256)s.strike_damage=strike_damage;
 s.critical=boolean(r,field(r,a,"critical"));
 s.hp=nkey(r,a,"hp");s.food=nkey(r,a,"food");s.time=nkey(r,0,"time");int oxygen=field(r,a,"oxygen");s.oxygen=oxygen>=0?nkey(r,a,"oxygen"):20;
 int biome=field(r,0,"biome");
 /* Same role ordering as Native's BIO_* terrain IDs. Depths is an
    independent dimension, not another surface biome. */
 const char *surface_biomes[]={"meadow","forest","desert","acacia","birch","cherry","snow","ocean"};
 for(size_t i=0;i<sizeof(surface_biomes)/sizeof(*surface_biomes);i++)
  if(eq(r,biome,surface_biomes[i])){s.biome=(int)i+1;break;}
 s.dimension=eq(r,biome,"depths");
 int place=field(r,0,"landmark");
 const char *const sites[]={"","Деревня","Заброшенная обсерватория","Покинутый лагерь","Каменный причал","Бастион Горна","Следы старой кладки","Тлеющие глубины"};
 for(int i=1;i<8;i++)if(eq(r,place,sites[i])){s.landmark=i;break;}
 s.weather=!s.dimension&&s.biome!=3&&eq(r,field(r,0,"weather"),"rain")?(s.biome==7?VF_SNOW:VF_RAIN):VF_CLEAR;
 int bag=field(r,a,"bag");
 if(bag>=0){int k=0;for(unsigned i=(unsigned)bag+1;i<r->t[bag].next&&k<VF_SLOTS;i=r->t[i].next,k++){
  str(r,field(r,(int)i,"id"),s.bag[k].id,sizeof(s.bag[k].id));
  s.bag[k].count=intsafe(nkey(r,(int)i,"n"),0,65535,0);
  s.bag[k].durability=intsafe(nkey(r,(int)i,"dur"),0,65535,0);
 }}
 int t=field(r,a,"target"), b=field(r,t,"block");
 if(b>=0&&eq(r,field(r,t,"kind"),"block")){
  s.target=1;s.tx=intsafe(nkey(r,b,"x"),-65536,65536,0);s.ty=intsafe(nkey(r,b,"y"),-65536,65536,0);s.tz=intsafe(nkey(r,b,"z"),-65536,65536,0);
  s.progress=nkey(r,t,"progress");str(r,field(r,t,"name"),s.target_name,sizeof(s.target_name));
 }else if(eq(r,field(r,t,"kind"),"villager"))s.actor_target=19;
 else if(eq(r,field(r,t,"kind"),"mob"))s.actor_target=snapshot_mob(r,field(r,t,"name"));
 if(s.actor_target)s.actor_hp=nkey(r,t,"hp");
 int mark=field(r,a,"survey");
 if(field_is(r,mark,'{')){
  int kind=field(r,mark,"kind");
  s.route_kind=eq(r,kind,"village")?1:eq(r,kind,"station")?2:eq(r,kind,"camp")?3:0;
  s.route_x=field_int(r,mark,"x",-2048,2047,2048);
  s.route_y=field_int(r,mark,"y",1,63,0);
  s.route_z=field_int(r,mark,"z",-2048,2047,2048);
  if(s.route_x==2048||!s.route_y||s.route_z==2048)s.route_kind=0;
 }
 int log=field(r,a,"surveyLog");
 if(field_is(r,log,'['))for(unsigned j=(unsigned)log+1;j<r->t[log].next&&s.route_history<VF_JOURNAL_MARKS;j=r->t[j].next){
  int m=(int)j,kind=field(r,m,"kind");
  VFJournalMark v={eq(r,kind,"village")?1:eq(r,kind,"station")?2:eq(r,kind,"camp")?3:0,
   field_int(r,m,"x",-2048,2047,2048),field_int(r,m,"y",1,63,0),field_int(r,m,"z",-2048,2047,2048)};
  if(!v.kind||v.x==2048||!v.y||v.z==2048)continue;
  s.journal[s.route_history++]=v;
  snprintf(s.route_return_id,sizeof(s.route_return_id),"%s:%d:%d:%d",vf_journal_kind(v.kind),v.x,v.y,v.z);
 }
 net_station(r,field(r,a,"station"),&s);
 if(s.station==VS_TRADE){
  int role=field(r,0,"tradeProfession"),q=field(r,0,"trades");
  s.profession=eq(r,role,"Фермер")?8:eq(r,role,"Рыбак")?10:eq(r,role,"Плотник")?11:eq(r,role,"Каменщик")?12:0;
  if(q>=0)for(unsigned j=(unsigned)q+1;j<r->t[q].next&&s.offer_count<VF_OFFERS;j=r->t[j].next){
   int i=(int)j;VFOffer *o=s.offers+s.offer_count++;
   str(r,field(r,i,"id"),o->id,sizeof(o->id));str(r,field(r,i,"cost"),o->in.id,sizeof(o->in.id));str(r,field(r,i,"reward"),o->out.id,sizeof(o->out.id));
   o->in.count=intsafe(nkey(r,i,"n"),0,64,0);o->out.count=intsafe(nkey(r,i,"count"),0,64,0);
  }
 }
 str(r,field(r,a,"notice"),s.notice,sizeof(s.notice));
 int fish=field(r,a,"fishing"),bob=field(r,fish,"bobber");
 if(bob>=0){
  s.fishing=1;s.bite=s.time>=nkey(r,fish,"biteAt");s.fish_open=boolean(r,field(r,fish,"openWater"));s.bob_x=nkey(r,bob,"x");s.bob_y=nkey(r,bob,"y");s.bob_z=nkey(r,bob,"z");
 }
 /* Visible players, hostile mobs, incoming shots and residents have
    priority over potentially numerous stacks of dropped loot. */
 s.open_chest_count=net_scene_points(r,field(r,0,"openChests"),s.open_chests);
 s.heat_count=net_scene_points(r,field(r,0,"heatSources"),s.heat_sources);
 ActorHistory next_actor[VF_ACTORS]={0};
 const char *groups[]={"players","mobs","projectiles","villagers","drops"};
 for(int l=0;l<5;l++){
  int q=field(r,0,groups[l]);
  if(q<0)continue;
  for(unsigned i=(unsigned)q+1;i<r->t[q].next&&s.actor_count<VF_ACTORS;i=r->t[i].next){
   int p2=field(r,(int)i,"pos"),kind=field(r,(int)i,"kind"),type;
   if(p2<0)continue;
   if(l==0)type=6;
   else if(l==1)type=snapshot_mob(r,kind);
   else if(l==2){
    if(eq(r,kind,"ember"))type=17;
    else if(eq(r,kind,"arrow"))type=18;
    else continue;
   }else type=l==3?19:5;
   VFActor v={.x=(float)nkey(r,p2,"x"),.y=(float)nkey(r,p2,"y"),.z=(float)nkey(r,p2,"z"),.type=type,
      .yaw=(float)remainder(nkey(r,(int)i,"yaw"),6.283185307179586)};
   if(fabs(v.x-s.x)>=42||fabs(v.z-s.z)>=42||fabs(v.y-s.y)>=42)continue;
   if(l==2){
    double pitch=nkey(r,(int)i,"pitch");v.pitch=(float)fmax(-1.57079633,fmin(1.57079633,pitch));
   }else if(l==1&&type>=13&&type<=16){
    int cue=field(r,(int)i,"attackCue");
    v.cue=eq(r,cue,"ember")?VF_CUE_EMBER:eq(r,cue,"arrow")?VF_CUE_ARROW:
      eq(r,cue,"slash")?VF_CUE_SLASH:eq(r,cue,"slam")?VF_CUE_SLAM:VF_CUE_NONE;
    int target=field(r,(int)i,"attackTarget");
    if((v.cue==VF_CUE_ARROW||v.cue==VF_CUE_EMBER)&&field_is(r,target,'{')){
     double x=nkey(r,target,"x"),y=nkey(r,target,"y"),z=nkey(r,target,"z");
     if(isfinite(x)&&isfinite(y)&&isfinite(z)&&fabs(x-v.x)<=36&&fabs(y-v.y)<=36&&fabs(z-v.z)<=36){
      v.has_target=1;v.target_x=(float)x;v.target_y=(float)y;v.target_z=(float)z;
     }
    }
   }
   ActorHistory *track=&next_actor[s.actor_count];
   if(l==0||l==1||l==3){
    str(r,field(r,(int)i,"id"),track->id,sizeof(track->id));
    track->x=v.x;track->z=v.z;track->when=s.time;
    if(track->id[0])for(int k=0;k<VF_ACTORS;k++){
     const ActorHistory *old=actor_prev+k;
     if(strcmp(old->id,track->id))continue;
     float moved=hypotf(old->x-v.x,old->z-v.z);double dt=s.time-old->when;
     if(dt>=0&&dt<1&&moved<3){
      track->walk_until=moved>.012f?s.time+.16:old->walk_until;
      v.moving=s.time<track->walk_until;
     }
     break;
    }
   }
   s.actors[s.actor_count++]=v;
  }
 }
 memcpy(actor_prev,next_actor,sizeof(actor_prev));
 uint64_t rev=revision(r,0,"rev");
 int z=field(r,0,"changes"),reset=boolean(r,field(r,0,"reset"));
 int mo=field(r,0,"motion"),ground=field(r,mo,"ground");
 double ack=num(r,field(r,0,"moveAck"),-1);
 VNMotion m={0};
 m.split=ack>=0&&ack<9007199254740992.0&&floor(ack)==ack;
 if(m.split)m.ack=(uint64_t)ack;
 m.tools=boolean(r,field(r,0,"streamTools"));
 m.ground=ground<0?-1:boolean(r,ground);
 m.deaths=intsafe(nkey(r,field(r,a,"survival"),"deaths"),0,2147483647,0);
 int dl=field(r,0,"depthsLegacy");
 m.depths_expanded=s.dimension&&dl>=0&&!boolean(r,dl);
 m.vx=fmax(-12,fmin(12,nkey(r,mo,"vx")));m.vz=fmax(-12,fmin(12,nkey(r,mo,"vz")));
 m.vy=fmax(-30,fmin(10,nkey(r,mo,"vy")));
 m.received_ms=SDL_GetTicks64();m.rtt_ms=m.received_ms-asked;
 SDL_LockMutex(lock);
 if(m.split&&m.ack>move_sequence)move_sequence=m.ack;
 m.serial=view_motion.serial+1;
 m.hard=view_hard_pending||reset||view.dimension!=s.dimension||view_motion.deaths!=m.deaths||
  view_motion.depths_expanded!=m.depths_expanded||
  (view.revision&&view.time>s.time+2);
 view_hard_pending=0;view_motion=m;
 s.revision=view.revision;
 s.field=net_field(r,field(r,0,"field"));s.quest=net_quest(r,field(r,0,"villageQuest"));
 if(s.field.available&&!field_newer(&s.field,&view.field))s.field=view.field;
 uint64_t chat_seq=revision(r,0,"chatSeq");s.chat_seq=chat_seq;
 if(chat_seq<chat_since){chat_since=0;chat_history_count=0;}
 int chat=field(r,0,"chat");uint64_t new_seq=chat_since;
 if(chat>=0)for(unsigned j=(unsigned)chat+1;j<r->t[chat].next;j=r->t[j].next){
  int i=(int)j;uint64_t sequence=revision(r,i,"seq");
  if(sequence<=new_seq||sequence>chat_seq)continue;
  VFChat l={0};str(r,field(r,i,"name"),l.who,sizeof(l.who));str(r,field(r,i,"text"),l.text,sizeof(l.text));
  new_seq=sequence;if(!l.who[0]||!l.text[0])continue;
  if(chat_history_count==VF_CHAT_HISTORY){memmove(chat_history,chat_history+1,(VF_CHAT_HISTORY-1)*sizeof(VFChat));chat_history_count--;}
  chat_history[chat_history_count++]=l;new_seq=sequence;
 }
 chat_since=new_seq>s.chat_seq?s.chat_seq:new_seq;
 s.chat_count=chat_history_count<VF_CHAT?chat_history_count:VF_CHAT;
 if(s.chat_count)memcpy(s.chat,chat_history+chat_history_count-s.chat_count,(size_t)s.chat_count*sizeof(VFChat));
 s.scene_epoch=view.scene_epoch;
 if(reset||s.dimension!=view.dimension||m.hard){s.scene_epoch++;s.scene_seq=0;s.scene_event_count=0;}
 else {s.scene_seq=view.scene_seq;s.scene_event_count=view.scene_event_count;memcpy(s.scene_events,view.scene_events,sizeof(s.scene_events));}
 if(reset){memset(chunks,0,sizeof(chunks));s.revision++;}
 if(z>=0&&!reset)for(unsigned i=(unsigned)z+1;i<r->t[z].next;i=r->t[i].next){
  uint64_t r2=revision(r,(int)i,"rev");
  int x=intsafe(nkey(r,(int)i,"x"),-65536,65536,0),y=intsafe(nkey(r,(int)i,"y"),0,63,-1),z2=intsafe(nkey(r,(int)i,"z"),-65536,65536,0),bl=intsafe(nkey(r,(int)i,"block"),0,255,-1);
  if(y<0||bl<0)continue;
  int cx=(int)floor(x/16.),cz=(int)floor(z2/16.);
  for(int q=0;q<REMOTE_CHUNKS;q++)if(chunks[q].ready&&chunks[q].x==cx&&chunks[q].z==cz&&chunks[q].rev<r2){
   int at=(y*16+z2-cz*16)*16+x-cx*16;
   if(bl==0&&r2>since_rev&&!m.hard)vf_scene_leaf_removed(&s,x,y,z2,chunks[q].bytes[at]);
   chunks[q].bytes[at]=(uint8_t)bl;s.revision++;
  }
 }
 since_rev=rev;view=s;
 SDL_UnlockMutex(lock);
}
static void seterr(const char *s){SDL_LockMutex(lock);snprintf(error_text,sizeof(error_text),"%s",s);joined=-1;SDL_UnlockMutex(lock);}
static int motion_main(void *arg){
 unsigned d=*(const unsigned *)arg;
 SDL_Delay(12*d);
 char req[650];char *buffer=malloc(REPLY_MOTION);if(!buffer)return 0;
 while(current()){
  SDL_LockMutex(lock);
  VFInput in=input;uint64_t seq=move_sequence,now=SDL_GetTicks64();
  in.jump=in.jump||jump_pending;in.attack=in.attack||attack_pending;
  int tools_dirty=in.slot!=motion_sent_input.slot||fabsf(in.yaw-motion_sent_input.yaw)>.025f||fabsf(in.pitch-motion_sent_input.pitch)>.025f;
  int active=!!(in.forward||in.strafe||in.jump||in.crouch||in.attack||tools_dirty);
  int edge=active!=motion_was_active;
  int awaiting_stop=motion_stop_seq&&view_motion.ack<motion_stop_seq;
  int send=joined==1&&streamed&&!recovering&&inflight<(active?MOTION_LANES-1:MOTION_LANES)&&
   (active||motion_was_active||awaiting_stop)&&
   (edge||now-motion_sent_ms>=(uint64_t)(active?MOTION_PERIOD_MS:2*MOTION_PERIOD_MS));
  if(send){
   jump_pending=attack_pending=0;seq=++move_sequence;inflight++;
   motion_sent_ms=now;motion_was_active=active;motion_sent_input=in;
   if(active)motion_stop_seq=0;else if(!motion_stop_seq)motion_stop_seq=seq;
  }
  SDL_UnlockMutex(lock);
  if(!send){SDL_Delay(20);continue;}
  snprintf(req,sizeof(req),"{\"token\":\"%s\",\"moveSeq\":%llu,\"input\":{\"forward\":%.3f,\"strafe\":%.3f,\"yaw\":%.5f,\"jump\":%s,\"sprint\":%s,\"crouch\":%s,\"autoJump\":%s},\"tools\":{\"pitch\":%.5f,\"slot\":%d,\"attack\":%s}}",session,(unsigned long long)seq,
   in.forward,in.strafe,in.yaw,in.jump?"true":"false",in.sprint?"true":"false",in.crouch?"true":"false",in.auto_jump?"true":"false",in.pitch,in.slot,in.attack?"true":"false");
  Res b={buffer,0,REPLY_MOTION};(void)send_http("/api/input",req,0,&b,2350);
  SDL_LockMutex(lock);inflight--;SDL_UnlockMutex(lock);
  SDL_Delay(10);
 }
 free(buffer);transport_cleanup();return 0;
}
/* Explicit same-device mode only. A different process or incompatible service
 * at the fixed port must not receive an existing room profile. No redirects. */
static int direct_local;
static int direct_phase(Tok *tokens){
 char metadata[2048];Res probe={metadata,0,sizeof(metadata)};
 int status=send_http("/api/coop",NULL,0,&probe,1850);
 Reader r={metadata,tokens,0,0};
 if(status!=200||!root_json(&r))return status?VN_RELAY_UNKNOWN:VN_RELAY_UNREACHABLE;
 int direct=-1,invite=-1,enabled=-1;
 for(unsigned j=1;j+1<r.t[0].next;j=r.t[j+1].next){
  if(memchr(r.s+r.t[j].start,92,r.t[j].end-r.t[j].start))return VN_RELAY_UNKNOWN;
  if(eq(&r,(int)j,"direct")){if(direct>=0)return VN_RELAY_UNKNOWN;direct=(int)j+1;}
  if(eq(&r,(int)j,"requiresInvite")){if(invite>=0)return VN_RELAY_UNKNOWN;invite=(int)j+1;}
  if(eq(&r,(int)j,"enabled")){if(enabled>=0)return VN_RELAY_UNKNOWN;enabled=(int)j+1;}
 }
 return boolean(&r,enabled)&&boolean(&r,direct)&&invite>=0&&r.t[invite].end-r.t[invite].start==5&&!memcmp(r.s+r.t[invite].start,"false",5)?VN_RELAY_ONLINE:VN_RELAY_UNKNOWN;
}
static int resume_same(Res *b,Tok *tokens){
 SDL_LockMutex(lock);
 recovering=1;pending=jump_pending=attack_pending=0;outgoing_chat[0]=0;
 relay_phase=VN_RELAY_RESUMING;
 snprintf(note,sizeof(note),"Восстанавливаю тот же профиль");
 SDL_UnlockMutex(lock);
 for(int i=0;i<150&&current();i++){
  SDL_LockMutex(lock);int n=inflight;SDL_UnlockMutex(lock);if(!n)break;SDL_Delay(18);
 }
 char req[320];
 snprintf(req,sizeof(req),"{\"name\":\"%s\",\"invite\":\"%s\",\"token\":\"%s\",\"resume\":true}",display_name,invite_key,session);
 int ok=0;
 for(int j=0;j<5&&current();j++){
  if(direct_local&&direct_phase(tokens)!=VN_RELAY_ONLINE){SDL_Delay(350+j*300);continue;}
  if(!current())break;
  int code=send_http("/api/join",req,0,b,3300);Reader r={b->str,tokens,0,0};char got[49]={0};
  if(code==200&&root_json(&r)){
   str(&r,field(&r,0,"token"),got,sizeof(got));
   ok=hex_session(got)&&!strcmp(got,session);break;
  }
  if(code==403||code==409)break;
  SDL_Delay(350+j*300);
 }
 SDL_LockMutex(lock);recovering=0;
 if(ok){relay_phase=VN_RELAY_ONLINE;snprintf(note,sizeof(note),"Соединение восстановлено");memset(chunks,0,sizeof(chunks));since_rev=0;view.revision++;joined=1;view_hard_pending=1;motion_stop_seq=0;motion_was_active=0;motion_sent_ms=0;memset(&motion_sent_input,0,sizeof(motion_sent_input));}
 SDL_UnlockMutex(lock);
 return ok;
}
static int control_main(void *unused){
 (void)unused;char *buffer=malloc(REPLY_MAX);Tok *tokens=calloc(16000,sizeof(Tok));
 if(!buffer||!tokens){seterr("Нет памяти");goto done;}
 char req[VF_CHAT_TEXT*2+256];
 Res b={buffer,0,REPLY_MAX};
 int code=0,phase;Reader r={buffer,tokens,0,0};
 if(direct_local)phase=direct_phase(tokens);
 else{code=send_http("/api/relay",NULL,0,&b,2400);phase=code==200?public_relay_phase(&r):code?VN_RELAY_UNKNOWN:VN_RELAY_UNREACHABLE;}
 set_relay_phase(phase);
 if(!current())goto done;
 if(direct_local&&phase!=VN_RELAY_ONLINE){seterr(phase==VN_RELAY_UNREACHABLE?"Нет локального хоста. Запусти Go с -peer-local.":"По адресу 127.0.0.1:8081 нет совместимого DirectPlay.");goto done;}
 if(probe_only){
  SDL_LockMutex(lock);joined=2;SDL_UnlockMutex(lock);goto done;
 }
 if(!current())goto done;
 if(phase==VN_RELAY_ELECTING){seterr("Ведущий ещё запускает общий мир.");goto done;}
 if(phase==VN_RELAY_OFFLINE){seterr("Устройство ведущего не на связи. Попроси запустить комнату.");goto done;}
 snprintf(req,sizeof(req),"{\"name\":\"%s\",\"invite\":\"%s\",\"token\":\"%s\",\"resume\":%s}",
  display_name,invite_key,previous_profile,previous_profile[0]?"true":"false");
 code=send_http("/api/join",req,0,&b,4200);r=(Reader){buffer,tokens,0,0};
 if(code==200&&root_json(&r))str(&r,field(&r,0,"token"),session,sizeof(session));
 if(previous_profile[0]&&hex_session(session)&&strcmp(previous_profile,session)){
  memset(session,0,sizeof(session));seterr("Сервер вернул другой профиль. Старый профиль не заменён.");goto done;
 }
 if(!hex_session(session)){
  if(code!=200&&root_json(&r)){
   int p=relay_error_phase(&r);if(p)set_relay_phase(p);
   char err[VF_TEXT];str(&r,field(&r,0,"error"),err,sizeof(err));if(*err){seterr(err);goto done;}
  }
  if(!code)set_relay_phase(VN_RELAY_UNREACHABLE);
  seterr(code?"Не удалось войти в комнату":direct_local?"Нет ответа от локального хоста. Проверь -peer-local.":"Нет ответа от ретранслятора. Проверь интернет и запущен ли ведущий.");goto done;
 }
 int failures=0;
 while(current()){
  SDL_LockMutex(lock);
  VFInput v=input;uint64_t rev=since_rev, read_chat=chat_since, serial=ui_serial;
  int ui_changed=serial!=ui_ack;
  char chat[VF_CHAT_TEXT];memcpy(chat,outgoing_chat,sizeof(chat));
  int action=pending,which=op,from=op_from,to=op_to;
  char id[48];memcpy(id,op_id,sizeof(id));
  if(!streamed){v.jump=v.jump||jump_pending;v.attack=v.attack||attack_pending;jump_pending=attack_pending=0;}
  SDL_UnlockMutex(lock);
  snprintf(req,sizeof(req),"{\"token\":\"%s\",\"since\":%llu,\"chatSince\":%llu,\"uiInput\":%s,\"input\":{\"forward\":%.3f,\"strafe\":%.3f,\"yaw\":%.5f,\"pitch\":%.5f,\"jump\":%s,\"sprint\":%s,\"crouch\":%s,\"attack\":%s,\"slot\":%d,\"autoJump\":%s}}",
   session,(unsigned long long)rev,(unsigned long long)read_chat,ui_changed?"true":"false",v.forward,v.strafe,v.yaw,v.pitch,v.jump?"true":"false",v.sprint?"true":"false",v.crouch?"true":"false",v.attack?"true":"false",v.slot,v.auto_jump?"true":"false");
  uint64_t asked=SDL_GetTicks64();
  code=send_http("/api/tick",req,0,&b,2550);r=(Reader){buffer,tokens,0,0};
  if(code==200&&root_json(&r)){
   parse_snapshot(&r,asked);
   SDL_LockMutex(lock);joined=1;relay_phase=VN_RELAY_ONLINE;ui_ack=serial;streamed=boolean(&r,field(&r,0,"streamTools"));SDL_UnlockMutex(lock);failures=0;
  }else if(code==401||++failures>=3){
   SDL_LockMutex(lock);int lost=pending||outgoing_chat[0];SDL_UnlockMutex(lock);
   if(resume_same(&b,tokens)){failures=0;
    if(lost){SDL_LockMutex(lock);snprintf(note,sizeof(note),"Связь восстановлена. Неотправленное действие отменено; проверь инвентарь.");SDL_UnlockMutex(lock);}
    continue;}
   seterr("Тот же профиль восстановить не удалось. Проверь, запущен ли ведущий.");break;
  }else {SDL_Delay(38);continue;}
  if(chat[0]){
   char escaped[VF_CHAT_TEXT*2];size_t n=0;
   for(size_t j=0;chat[j]&&n+2<sizeof(escaped);j++){
    if(chat[j]=='"'||chat[j]=='\\')escaped[n++]='\\';
    escaped[n++]=chat[j];
   }
   escaped[n]=0;
   snprintf(req,sizeof(req),"{\"token\":\"%s\",\"text\":\"%s\"}",session,escaped);
   int status=send_http("/api/message",req,0,&b,2100);
   SDL_LockMutex(lock);outgoing_chat[0]=0;SDL_UnlockMutex(lock);
   if(status!=200||chat[0]=='/'){
    r=(Reader){buffer,tokens,0,0};char result[VF_TEXT]={0};
    if(root_json(&r))str(&r,field(&r,0,status==200?"result":"error"),result,sizeof(result));
    if(!result[0])snprintf(result,sizeof(result),status==200?"Команда выполнена":"Сообщение не подтверждено");
    SDL_LockMutex(lock);snprintf(note,sizeof(note),"@chat:%.248s",result);SDL_UnlockMutex(lock);
   }
  }
  if(action&&code==200){
   const char *names[]={"use","craft","drop","swap","close","chestPut","chestTake","chestMove","kilnPut","kilnTake","chestPut","chestPut","chestTake","chestTake","trade","surveyReturn","fieldAccept","fieldCancel","fieldClaim","swap","swap","chestMove","chestMove","pvp","questAccept","questCancel","questDeliver"};
   const char *name=which>=0&&which<(int)(sizeof(names)/sizeof(*names))?names[which]:"close";
   const char *amount=which==VA_CHEST_ONE||which==VA_TAKE_ONE||which==VA_SWAP_ONE||which==VA_CHEST_MOVE_ONE?"one":which==VA_CHEST_HALF||which==VA_TAKE_HALF||which==VA_SWAP_HALF||which==VA_CHEST_MOVE_HALF?"half":"";
   snprintf(req,sizeof(req),"{\"token\":\"%s\",\"kind\":\"%s\",\"id\":\"%s\",\"from\":%d,\"to\":%d,\"amount\":\"%s\",\"enabled\":%s,\"aim\":{\"yaw\":%.5f,\"pitch\":%.5f}}",session,name,id,from,to,amount,(which==VA_PVP&&from)?"true":"false",v.yaw,v.pitch);
   code=send_http("/api/action",req,0,&b,2100);r=(Reader){buffer,tokens,0,0};
   SDL_LockMutex(lock);pending=0;SDL_UnlockMutex(lock);
   char info[VF_TEXT]={0};
   if(code==200){
    if(which>=VA_FIELD_ACCEPT&&which<=VA_FIELD_CLAIM){
     VFField board={0};
     if(root_json(&r))board=net_field(&r,field(&r,0,"field"));
     SDL_LockMutex(lock);
     if(board.available&&field_newer(&board,&view.field))view.field=board;
     SDL_UnlockMutex(lock);
     if(board.available&&which==VA_FIELD_CLAIM)snprintf(info,sizeof(info),"Зачтено. Отметка появилась в журнале.");
     if(!board.available)snprintf(info,sizeof(info),"Не удалось прочитать поручение");
    }
    if(which>=VA_QUEST_ACCEPT&&which<=VA_QUEST_DELIVER){
     VFQuest q={0};if(root_json(&r))q=net_quest(&r,field(&r,0,"villageQuest"));
     if(q.available){SDL_LockMutex(lock);view.quest=q;SDL_UnlockMutex(lock);
      snprintf(info,sizeof(info),"%s",which==VA_QUEST_ACCEPT?"Поручение жителя принято":which==VA_QUEST_CANCEL?"Поручение отменено":"Поручение выполнено");}
     else snprintf(info,sizeof(info),"Ответ поручения не подтверждён");
    }
    if(which==VA_CRAFT)snprintf(info,sizeof(info),"Рецепт изготовлен");
    if(which==VA_TRADE)snprintf(info,sizeof(info),"Обмен состоялся");
    if(which==VA_USE&&root_json(&r)){
     int st=field(&r,0,"station");
     SDL_LockMutex(lock);net_station(&r,st,&view);
     if(view.workbench)snprintf(info,sizeof(info),"@workbench");
     else if(view.station==VS_CHEST)snprintf(info,sizeof(info),"@chest");
     else if(view.station==VS_KILN)snprintf(info,sizeof(info),"@furnace");
     else if(view.station==VS_TRADE)snprintf(info,sizeof(info),"@trade");
     SDL_UnlockMutex(lock);
    }
   }else{
    if(root_json(&r))str(&r,field(&r,0,"error"),info,sizeof(info));
    if(!*info)snprintf(info,sizeof(info),"Ответ потерян. Проверь результат; повтор автоматически не отправлен.");
   }
   if(*info){
    SDL_LockMutex(lock);
    if(which>=VA_FIELD_ACCEPT&&which<=VA_FIELD_CLAIM)snprintf(note,sizeof(note),"@field:%.248s",info);
    else snprintf(note,sizeof(note),"%s",info);
    SDL_UnlockMutex(lock);
   }
  }
  SDL_Delay(38);
 }
 if(!direct_local||direct_phase(tokens)==VN_RELAY_ONLINE){
  snprintf(req,sizeof(req),"{\"token\":\"%s\",\"kind\":\"leave\"}",session);
  (void)send_http("/api/action",req,0,&b,850);
 }
 done:free(tokens);free(buffer);transport_cleanup();
 SDL_LockMutex(lock);control_done=1;SDL_UnlockMutex(lock);
 return 0;
}
static int terrain_main(void *unused){
 (void)unused;char *buf=malloc(REPLY_CHUNK);Tok *tokens=calloc(16000,sizeof(Tok));
 if(!buf||!tokens){free(buf);free(tokens);return 0;}
 while(current()){
  SDL_LockMutex(lock);
  int ix=-1;
  if(joined==1&&!recovering){
   double best=1e9;
   for(int i=0;i<REMOTE_CHUNKS;i++)if(chunks[i].used&&!chunks[i].ready){
    double d=hypot(chunks[i].x-floor(view.x/16),chunks[i].z-floor(view.z/16));
    if(d<best){best=d;ix=i;}
   }
  }
  int x=ix<0?0:chunks[ix].x,z=ix<0?0:chunks[ix].z;
  SDL_UnlockMutex(lock);
  if(ix<0){SDL_Delay(35);continue;}
  char path[80];snprintf(path,sizeof(path),"/api/chunk?x=%d&z=%d",x,z);
  Res b={buf,0,REPLY_CHUNK};int code=send_http(path,NULL,1,&b,2400);
  uint8_t data[VF_CHUNK];Reader r={buf,tokens,0,0};
  if(code==200&&root_json(&r)&&nkey(&r,0,"x")==x&&nkey(&r,0,"z")==z&&bytes(&r,field(&r,0,"data"),data)){
   uint64_t rev=revision(&r,0,"rev");
   SDL_LockMutex(lock);
   if(chunks[ix].used&&chunks[ix].x==x&&chunks[ix].z==z&&rev>=since_rev){
    chunks[ix].ready=1;chunks[ix].rev=rev;memcpy(chunks[ix].bytes,data,VF_CHUNK);view.revision++;
   }
   SDL_UnlockMutex(lock);
  }
  SDL_Delay(code==200?22:280);
 }
 free(buf);free(tokens);transport_cleanup();return 0;
}
static int valid_display_name(const char *s){
 if(!s||!*s)return 0;
 int n=0;
 for(const unsigned char *a=(const unsigned char *)s;*a;){
  unsigned char c=*a++;int remain=0;
  if(c<0x80){if(!isalnum(c)&&c!='_'&&c!='-')return 0;}
  else if(c>=0xc2&&c<=0xdf)remain=1;
  else if(c>=0xe0&&c<=0xef)remain=2;
  else if(c>=0xf0&&c<=0xf4)remain=3;
  else return 0;
  while(remain--)if((*a++&0xc0)!=0x80)return 0;
  if(++n>16)return 0;
 }
 return 1;
}
int vn_start(const char *code,const char *endpoint,char *err){
 char name[17];snprintf(name,sizeof(name),"Native%05u",(unsigned)(SDL_GetPerformanceCounter()%100000));
 return vn_start_named(code,endpoint,name,NULL,err);
}
static const char vn_live_origin[]="https://voxel-frontier-relay.onrender.com";
static int invite_code_parse(const char *text,char out[41],int local){
 if(!out)return 0;
 out[0]=0;if(!text)return 0;
 while(isspace((unsigned char)*text))text++;
 if(!strncmp(text,vn_live_origin,sizeof(vn_live_origin)-1)){
  text+=sizeof(vn_live_origin)-1;if(*text=='/')text++;
  if(strncmp(text,"#coop=",6))return 0;
  text+=6;
 }
 char normalized[41];int n=0;
 for(;*text;text++){
  unsigned char c=(unsigned char)*text;
  if(c=='-'||isspace(c))continue;
  if(c>127||!isalnum(c)||n>=40)return 0;
  normalized[n++]=(char)toupper(c);
 }
 if(n<12)return 0;
 normalized[n]=0;
 if(!local&&(n!=24||strspn(normalized,"0123456789ABCDEFGHJKMNPQRSTVWXYZ")!=(size_t)n)){
  return 0;
 }
 memcpy(out,normalized,(size_t)n+1);return 1;
}
int vn_invite_code(const char *text,char out[41]){return invite_code_parse(text,out,0);}
static int vn_launch(const char *code,const char *endpoint,const char *name,const char *previous,int only_probe,int direct,char *err){
 if(lock)return 0;
#ifdef __ANDROID__
 if(direct)return 0;
#endif
 if(!only_probe&&!valid_display_name(name)){snprintf(err,VF_TEXT,"Имя: 1–16 букв, цифр, _ или -");return 0;}
 memset(invite_key,0,sizeof(invite_key));
 if(!direct&&!only_probe&&!invite_code_parse(code,invite_key,endpoint!=NULL)){snprintf(err,VF_TEXT,"Нужен гостевой код или точная HTTPS-ссылка комнаты.");return 0;}
 if(!only_probe){
  snprintf(display_name,sizeof(display_name),"%s",name);
  memset(previous_profile,0,sizeof(previous_profile));
  if(previous&&hex_session(previous))memcpy(previous_profile,previous,49);
 }else memset(invite_key,0,sizeof(invite_key));
 if(endpoint){
  const char *loop="http://127.0.0.1:";
  if(strncmp(endpoint,loop,strlen(loop)))return 0;
  const char *p2=endpoint+strlen(loop);
  if(!*p2||strlen(p2)>5||strspn(p2,"0123456789")!=strlen(p2))return 0;
  unsigned port=(unsigned)strtoul(p2,NULL,10);if(port<1||port>65535)return 0;
 }
 snprintf(origin,sizeof(origin),"%s",endpoint?endpoint:vn_live_origin);
#if !defined(_WIN32) && !defined(__ANDROID__)
 if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK){snprintf(err,VF_TEXT,"Не удалось включить HTTPS");return 0;}
#endif
 lock=SDL_CreateMutex();if(!lock){snprintf(err,VF_TEXT,"Не удалось запустить сеть");return 0;}
 memset(actor_prev,0,sizeof(actor_prev));memset(&view,0,sizeof(view));memset(&view_motion,0,sizeof(view_motion));view_hard_pending=1;memset(&input,0,sizeof(input));memset(chunks,0,sizeof(chunks));memset(session,0,sizeof(session));
 run=1;joined=pending=jump_pending=attack_pending=streamed=recovering=inflight=motion_was_active=0;
 since_rev=chat_since=ui_serial=ui_ack=motion_sent_ms=motion_stop_seq=0;chat_history_count=0;
 time_t epoch=time(NULL);move_sequence=epoch>0&&((uint64_t)epoch)<UINT64_C(9007199254)?(uint64_t)epoch*UINT64_C(1000000):0;
 memset(&motion_sent_input,0,sizeof(motion_sent_input));note[0]=error_text[0]=outgoing_chat[0]=0;
 probe_only=only_probe;direct_local=direct;control_done=0;relay_phase=VN_RELAY_CHECKING;
 control=SDL_CreateThread(control_main,"frontier-control",NULL);
 if(only_probe){
  if(control)return 1;
  vn_stop();snprintf(err,VF_TEXT,"Не удалось запустить проверку связи");return 0;
 }
 terrain=SDL_CreateThread(terrain_main,"frontier-chunks",NULL);
 static const unsigned lane[]={0,1,2,3,4,5,6,7,8,9};
 int started=0;
 for(int j=0;j<MOTION_LANES;j++){
  motion_workers[j]=SDL_CreateThreadWithStackSize(motion_main,"frontier-input",512*1024,(void *)(lane+j));
  if(motion_workers[j])started++;
 }
 if(!control||!terrain||started!=MOTION_LANES){vn_stop();snprintf(err,VF_TEXT,"Не удалось запустить соединение");return 0;}
 return 1;
}
int vn_start_named(const char *code,const char *endpoint,const char *name,const char *previous,char *err){
 return vn_launch(code,endpoint,name,previous,0,0,err);
}
int vn_check_relay(const char *endpoint,char *err){return vn_launch(NULL,endpoint,NULL,NULL,1,0,err);}
#ifndef __ANDROID__
int vn_start_direct(const char *name,const char *previous,char *err){return vn_launch(NULL,"http://127.0.0.1:8081",name,previous,0,1,err);}
int vn_check_direct(char *err){return vn_launch(NULL,"http://127.0.0.1:8081",NULL,NULL,1,1,err);}
#endif
int vn_relay_phase(void){
 if(!lock)return VN_RELAY_UNKNOWN;
 SDL_LockMutex(lock);int phase=relay_phase;SDL_UnlockMutex(lock);return phase;
}
void vn_cancel(void){if(lock){SDL_LockMutex(lock);run=0;SDL_UnlockMutex(lock);}}
int vn_profile(char token[49]){
 if(!lock||!token)return 0;
 SDL_LockMutex(lock);int ok=joined==1&&hex_session(session);
 if(ok)memcpy(token,session,49);
 SDL_UnlockMutex(lock);return ok;
}
void vn_stop(void){
 if(!lock)return;
 SDL_LockMutex(lock);run=0;SDL_UnlockMutex(lock);
 if(control)SDL_WaitThread(control,NULL);
 if(terrain)SDL_WaitThread(terrain,NULL);
 for(int j=0;j<MOTION_LANES;j++)if(motion_workers[j]){SDL_WaitThread(motion_workers[j],NULL);motion_workers[j]=NULL;}
 SDL_DestroyMutex(lock);lock=NULL;control=terrain=NULL;
 memset(session,0,sizeof(session));memset(invite_key,0,sizeof(invite_key));memset(previous_profile,0,sizeof(previous_profile));
#if !defined(_WIN32) && !defined(__ANDROID__)
 curl_global_cleanup();
#endif
}
int vn_ready(char *msg){if(!lock)return -1;SDL_LockMutex(lock);int v=!run?(control_done?-2:0):joined;if(v==-1)snprintf(msg,VF_TEXT,"%s",error_text);SDL_UnlockMutex(lock);return v;}
void vn_state(VFState *s){SDL_LockMutex(lock);*s=view;SDL_UnlockMutex(lock);}
void vn_frame(VFState *s,VNMotion *motion){SDL_LockMutex(lock);*s=view;*motion=view_motion;SDL_UnlockMutex(lock);}
void vn_input(const VFInput *i){
 SDL_LockMutex(lock);if(i->jump&&!input.jump)jump_pending=1;if(i->attack&&!input.attack)attack_pending=1;if(i->active)ui_serial++;input=*i;SDL_UnlockMutex(lock);
}
int vn_chunk(int x,int z,uint8_t *b){
 SDL_LockMutex(lock);
 int best=-1,ready=0;
 for(int i=0;i<REMOTE_CHUNKS;i++){
  if(chunks[i].used&&chunks[i].x==x&&chunks[i].z==z){
   chunks[i].touched=SDL_GetTicks();if((ready=chunks[i].ready))memcpy(b,chunks[i].bytes,VF_CHUNK);
   SDL_UnlockMutex(lock);return ready;
  }
  if(best<0||!chunks[i].used||(chunks[best].used&&chunks[i].touched<chunks[best].touched))best=i;
 }
 RemoteChunk *c=&chunks[best];c->used=1;c->x=x;c->z=z;c->ready=0;c->rev=0;c->touched=SDL_GetTicks();
 SDL_UnlockMutex(lock);return 0;
}
int vn_action(int kind,const char *id,int from,int to,char *msg){
 if(!lock||kind<VA_USE||kind>VA_QUEST_DELIVER){snprintf(msg,VF_TEXT,"Неизвестное действие или нет подключения");return 0;}
 const char *safe=kind==VA_ROUTE_RETURN?"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_:-":"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
 if(id&&(strlen(id)>=sizeof(op_id)||strspn(id,safe)!=strlen(id))){snprintf(msg,VF_TEXT,"Неизвестный предмет");return 0;}
 SDL_LockMutex(lock);if(recovering||joined!=1){SDL_UnlockMutex(lock);snprintf(msg,VF_TEXT,"Связь восстанавливается");return 0;}
 if(kind>=VA_QUEST_ACCEPT&&kind<=VA_QUEST_DELIVER&&!view.quest.available){SDL_UnlockMutex(lock);snprintf(msg,VF_TEXT,"Для поручений нужен обновлённый Go-хост");return 0;}
 if(pending){SDL_UnlockMutex(lock);snprintf(msg,VF_TEXT,"Предыдущее действие ещё обрабатывается");return 0;}
 pending=1;op=kind;op_from=from;op_to=to;snprintf(op_id,sizeof(op_id),"%s",id?id:"");SDL_UnlockMutex(lock);
 return 1;
}
int vn_event(char *msg){
 SDL_LockMutex(lock);int ok=*note!=0;if(ok){snprintf(msg,VF_TEXT,"%s",note);*note=0;}SDL_UnlockMutex(lock);return ok;
}

int vn_chat(const char *text,char *msg){
 if(!lock||!text||!*text||strlen(text)>=VF_CHAT_TEXT||vf_chat_char_count(text,strlen(text))<=0){
  snprintf(msg,VF_TEXT,"Сообщение: 1–256 символов, одна строка");return 0;
 }
 SDL_LockMutex(lock);
 if(recovering||joined!=1||outgoing_chat[0]){SDL_UnlockMutex(lock);snprintf(msg,VF_TEXT,"Не могу отправить сообщение сейчас");return 0;}
 snprintf(outgoing_chat,sizeof(outgoing_chat),"%s",text);
 SDL_UnlockMutex(lock);return 1;
}
int vn_chat_history(VFChat *out,int limit,int skip){
 if(!lock||!out||limit<=0||limit>VF_CHAT_HISTORY||skip<0)return 0;
 SDL_LockMutex(lock);
 int end=chat_history_count-skip;if(end<0)end=0;
 int n=end<limit?end:limit;
 if(n)memcpy(out,chat_history+end-n,(size_t)n*sizeof(*out));
 SDL_UnlockMutex(lock);return n;
}
