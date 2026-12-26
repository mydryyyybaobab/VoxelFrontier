/* Settings UI only; mode and input hooks use native engine APIs. */
static int settings_return;
static char settings_error_detail[48];
static void settings_record_result(void){
 settings_error=!settings_commit();
 if(settings_error)vf_storage_diagnostic(settings_error_detail,sizeof(settings_error_detail));
 else settings_error_detail[0]=0;
}
static float settings_shake_power,settings_prev_hp;
static int settings_prev_zone;

static void settings_apply(float *yaw,float *pitch){
 view_half=tanf((float)user_settings[NS_FOV]*0.00872664625997f);
 if(user_settings[NS_FOV]==75)view_half=.76732698798f;
 autojump=user_settings[NS_AUTOF];hud_details=user_settings[NS_HUD];
 fast_3d=user_settings[NS_LOW];
 if(game_volume!=user_settings[NS_VOLUME]&&audio_device)SDL_ClearQueuedAudio(audio_device);
 game_volume=user_settings[NS_VOLUME];
 int view=user_settings[NS_VIEW],iso=view==3;
 if(yaw&&pitch&&(zone==1||zone==4)&&iso!=iso_enabled)iso_switch(yaw,pitch);
 else iso_enabled=iso;
 eye_enabled=view==2;iso_ready=eye_ready=0;loaded=0;
 if(!user_settings[NS_SHAKE])settings_shake_power=0;
}
static void settings_adopt_view(void){
 user_settings[NS_VIEW]=iso_enabled?3:eye_enabled?2:1;
 (void)settings_commit();
}
static void settings_open(int in_game){
 settings_screen=1;settings_return=in_game;settings_selected=0;settings_error=0;settings_error_detail[0]=0;
 SDL_StopTextInput();
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(SDL_FALSE);
#endif
}
static void settings_close(float *yaw,float *pitch){
 settings_apply(yaw,pitch);
 settings_screen=0;
 (void)settings_return; /* Field pause remains behind the overlay. */
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode(SDL_FALSE);
#endif
}
static void settings_change(int id,int delta){
 NSField f=settings_fields[id];
 int next=user_settings[id]+delta*f.step;
 if(id==NS_VIEW||id==NS_GRAPHICS||f.hi==1){
  if(next<f.lo)next=f.hi;
  else if(next>f.hi)next=f.lo;
 }else next=SDL_clamp(next,f.lo,f.hi);
 if(next==user_settings[id])return;
 user_settings[id]=next;settings_record_result();
}
static const char *settings_value(int id,char out[48]){
 static const char *const views[]={"Авто","Обычное 3D","2D от первого лица","Изометрия 2.5D"};
 static const char *const quality[]={"Быстро","Баланс","Красиво","Кино (Ultra)"};
 int n=user_settings[id];
 switch(id){
 case NS_VIEW:return views[n];
 case NS_GRAPHICS:return quality[n];
 case NS_FOV:snprintf(out,48,"%d град.",n);return out;
 case NS_SENS:snprintf(out,48,"%d.%d x",n/10,n%10);return out;
 case NS_RANGE:snprintf(out,48,"%d чанков",n);return out;
 case NS_RES:snprintf(out,48,"%d.%02d x",n/100,n%100);return out;
 case NS_VOLUME:snprintf(out,48,"%d %%",n);return out;
 default:return n?"Включено":"Выключено";
 }
}
static void settings_draw(void){
 rect(0,0,WW,WH,0xc0101d19);
 rect(54,33,852,474,0xff79917b);rect(55,34,850,472,0xff172e29);
 label(76,57,"НАСТРОЙКИ",0xfff8e7c0,2,14);
 label(77,88,"Стрелки: выбор и изменение  /  Esc: назад",0xffd9d1ad,1,64);
 for(int i=0;i<NS_COUNT;i++){
  int x=76+i/6*415,y=117+i%6*49,w=391;
  rect(x,y,w,41,settings_selected==i?0xff42634d:0xff283b32);
  label(x+9,y+2,settings_fields[i].name,0xfff4eed7,1,33);
  char out[48];const char *v=settings_value(i,out);
  rect(x+8,y+21,26,17,0xff5c7562);label(x+15,y+21,"<",0xfff4eed7,1,2);
  rect(x+w-34,y+21,26,17,0xff5c7562);label(x+w-26,y+21,">",0xfff4eed7,1,2);
  label(x+44,y+21,v,0xffdceac2,1,36);
 }
 if(settings_error){
  char message[120];
  snprintf(message,sizeof(message),"Не удалось записать настройки (%s)",*settings_error_detail?settings_error_detail:"unknown");
  label(76,419,message,0xffffc58f,1,82);
 }
 else if(user_settings[NS_LOW])label(76,419,"Экономный режим ограничивает дальность и качество",0xffcfddc5,1,80);
 else if(user_settings[NS_GRAPHICS]==3)label(76,419,"Кино: мягкие тени, блики воды и световое свечение (3D)",0xffcfddc5,1,80);
 rect(76,449,248,40,0xff386253);label(90,459,"Назад",0xfff4eed7,1,30);
 rect(632,449,248,40,0xff435144);label(647,459,"По умолчанию",0xfff4eed7,1,30);
}
static void settings_click(int x,int y,float *yaw,float *pitch){
 if(y>=449&&y<489){
  if(x>=76&&x<324){settings_close(yaw,pitch);return;}
  if(x>=632&&x<880){
   const int d[NS_COUNT]=NS_DEFAULTS;memcpy(user_settings,d,sizeof(d));settings_record_result();return;
  }
 }
 for(int i=0;i<NS_COUNT;i++){
  int bx=76+i/6*415,by=117+i%6*49;
  if(x<bx||x>=bx+391||y<by||y>=by+41)continue;
  settings_selected=i;
  if(y>=by+18){if(x<bx+45)settings_change(i,-1);else settings_change(i,1);}
  return;
 }
}
static void settings_key(SDL_Keycode key,float *yaw,float *pitch){
 if(key==SDLK_ESCAPE||key==SDLK_AC_BACK||key==SDLK_F1)settings_close(yaw,pitch);
 else if(key==SDLK_UP)settings_selected=(settings_selected+NS_COUNT-1)%NS_COUNT;
 else if(key==SDLK_DOWN||key==SDLK_TAB)settings_selected=(settings_selected+1)%NS_COUNT;
 else if(key==SDLK_LEFT)settings_change(settings_selected,-1);
 else if(key==SDLK_RIGHT||key==SDLK_RETURN||key==SDLK_SPACE)settings_change(settings_selected,1);
}
static void settings_pulse(double hp,double dt){
 if(settings_prev_zone==zone&&settings_prev_hp>hp&&user_settings[NS_SHAKE])
  settings_shake_power=fminf(1.f,.45f+(float)(settings_prev_hp-hp)*.09f);
 settings_prev_hp=(float)hp;settings_prev_zone=zone;
 settings_shake_power=fmaxf(0,settings_shake_power-(float)(dt*3.6));
}
