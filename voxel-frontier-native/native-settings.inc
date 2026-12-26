/* Local preferences. Versioned, bounded, app-private sidecar; never a world. */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif !defined(VF_VITA)
#include <fcntl.h>
#include <unistd.h>
#endif
enum { NS_FOV,NS_SENS,NS_RANGE,NS_VIEW,NS_GRAPHICS,NS_LOW,NS_RES,NS_VOLUME,NS_COORDS,NS_HUD,NS_AUTOF,NS_SHAKE,NS_COUNT };
typedef struct {const char *name;int lo,hi,step;} NSField;
static const NSField settings_fields[NS_COUNT]={
 {"Поле зрения",55,105,1},{"Чувствительность",5,25,1},{"Дальность",2,5,1},
 {"Вид игры",0,3,1},{"Графика",0,3,1},{"Экономный режим",0,1,1},
 {"Масштаб рендера",75,150,25},{"Громкость",0,100,1},{"Координаты",0,1,1},
 {"Подробный HUD",0,1,1},{"Автопрыжок",0,1,1},{"Тряска при попадании",0,1,1}
};
#if defined(__ANDROID__) || defined(VF_VITA)
#define NS_DEVICE_LOW 1
#define NS_DEVICE_GRAPHICS 1
#define NS_DEVICE_JUMP 1
#else
#define NS_DEVICE_LOW 0
#define NS_DEVICE_GRAPHICS 2
#define NS_DEVICE_JUMP 0
#endif
#define NS_DEFAULTS {75,10,3,0,NS_DEVICE_GRAPHICS,NS_DEVICE_LOW,125,55,0,0,NS_DEVICE_JUMP,1}
static int user_settings[NS_COUNT]=NS_DEFAULTS;
static int settings_screen,settings_selected,settings_error;
static char settings_path[2080];
static int settings_radius(int eye,int iso){
 if(user_settings[NS_LOW]||eye)return 1;
 return iso?2:user_settings[NS_RANGE];
}
static int settings_parse(const char *text,int out[NS_COUNT]){
 const char *p=text;
 if(strncmp(p,"VFSET1 ",7))return 0;
 p+=7;
 for(int i=0;i<NS_COUNT;i++){
  while(*p==' ')p++;
  if(*p<'0'||*p>'9')return 0;
  int n=0;
  while(*p>='0'&&*p<='9'){
   n=n*10+*p++-'0';if(n>150)return 0;
  }
  NSField f=settings_fields[i];
  if(n<f.lo||n>f.hi||(n-f.lo)%f.step!=0)return 0;
  if(i<NS_COUNT-1&&*p!=' ')return 0;
  out[i]=n;
 }
 if(*p=='\r')p++;
 return *p=='\n'&&p[1]==0;
}
static int settings_read(const char *path){
 char data[512];size_t n;
 if(!vf_pref_read(path,data,sizeof(data),&n)||memchr(data,0,n))return 0;
 data[n]=0;
 int values[NS_COUNT];if(!settings_parse(data,values))return 0;
 memcpy(user_settings,values,sizeof(values));return 1;
}
static int settings_commit(void){
 if(!settings_path[0])return 1;
 char text[192];
 int n=snprintf(text,sizeof(text),"VFSET1");
 for(int i=0;i<NS_COUNT;i++){
  int wrote=snprintf(text+n,sizeof(text)-(size_t)n," %d",user_settings[i]);
  if(wrote<0||(size_t)wrote>=sizeof(text)-(size_t)n)return 0;
  n+=wrote;
 }
 if((size_t)n>=sizeof(text))return 0;
 text[n++]='\n';
 return vf_pref_write(settings_path,text,(size_t)n);
}
static void settings_load(const char *save){
 (void)save;
#if defined(VF_VITA)
 (void)snprintf(settings_path,sizeof(settings_path),"ux0:/data/VoxelFrontierNative/settings-v1.txt");
#elif defined(__ANDROID__)
 const char *slash=strrchr(save,'/');
 if(!slash)return;
 int n=snprintf(settings_path,sizeof(settings_path),"%.*s/settings-v1.txt",(int)(slash-save),save);
 if(n<=0||(size_t)n>=sizeof(settings_path)){settings_path[0]=0;return;}
#else
 char *p=SDL_GetPrefPath("Voxel Frontier","Native Preview");
 if(!p)return;
 int n=snprintf(settings_path,sizeof(settings_path),"%ssettings-v1.txt",p);
#ifndef _WIN32
 char *canonical=realpath(p,NULL);if(canonical){n=snprintf(settings_path,sizeof(settings_path),"%s/settings-v1.txt",canonical);free(canonical);}
#endif
 SDL_free(p);
 if(n<=0||(size_t)n>=sizeof(settings_path)){settings_path[0]=0;return;}
#endif
 (void)settings_read(settings_path);
}
