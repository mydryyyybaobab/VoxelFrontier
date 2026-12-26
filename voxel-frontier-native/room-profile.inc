/* Separate TLS-room and same-device DirectPlay profiles. Never send a
 * relay token to an untrusted loopback process, never persist invite proofs. */
#ifndef VF_VITA
static char profile_name[65]="Странник",profile_token[49],profile_path[2080];
static char direct_token[49],direct_path[2080];
static int editing_name=1;
static void load_room_profile(const char *path,char token[49],int use_name){
 if(!*path)return;
 char buf[160];size_t used=0;
 if(!vf_pref_read(path,buf,sizeof(buf),&used)||memchr(buf,0,used))return;
 buf[used]=0;char *newline=strchr(buf,'\n');if(!newline)return;
 *newline++=0;char *end=strchr(newline,'\n');if(!end||end[1])return;*end=0;
 if(!*buf||strlen(buf)>=sizeof(profile_name)||vf_chat_char_count(buf,strlen(buf))<=0)return;
 if(strlen(newline)!=48||strspn(newline,"0123456789ABCDEFabcdef")!=48)return;
 if(use_name)memcpy(profile_name,buf,strlen(buf)+1);
 memcpy(token,newline,49);
}
static void load_profile(void){
 int n=snprintf(profile_path,sizeof(profile_path),"%s.online",save_name);
 if(n<=0||(size_t)n>=sizeof(profile_path))profile_path[0]=0;
 load_room_profile(profile_path,profile_token,1);
#ifndef __ANDROID__
 n=snprintf(direct_path,sizeof(direct_path),"%s.direct",save_name);
 if(n<=0||(size_t)n>=sizeof(direct_path))direct_path[0]=0;
 load_room_profile(direct_path,direct_token,!profile_token[0]);
#endif
}
static int save_profile(int direct){
 const char *path=direct?direct_path:profile_path;char *token=direct?direct_token:profile_token;
 if(!*path||!vn_profile(token))return 0;
 char content[132];int count=snprintf(content,sizeof(content),"%s\n%s\n",profile_name,token);
 if(count<=0||(size_t)count>=sizeof(content))return 0;
 return vf_profile_write(path,content,(size_t)count);
}
#endif
