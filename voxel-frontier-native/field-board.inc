/* Native rendering of the browser board; the Go host remains authoritative. */
static int field_screen,field_confirm,roster_page; /* 1 pause, 2 board */
static uint64_t field_busy_until,field_at_rev;
static char field_message[VF_TEXT];
static const struct {const char *title,*line,*details;} orders[]={
 {NULL,NULL,NULL},
 {"Дерево для ночлега","Сруби 4 блока природного ствола.","Поставленные брёвна не считаются."},
 {"Каменная кладь","Киркой добудь 6 блоков природного камня.","Поставленный камень не считается."},
 {"По незнакомым тропам","Дойди до середины 4 новых участков.","Старт, пещеры и прыжки не считаются."},
 {"Огни у лагеря","Поставь 3 факела на разных местах.","Оставь их гореть до сдачи."},
 {"На глубокой воде","Поймай 3 рыбы на глубокой воде.","Лужи и сокровища не считаются."},
 {"Своя грядка","Посади пшеницу, морковь или картофель.","Нужны 3 разных места; ждать урожая не нужно."}
};
static void field_screen_set(int page){
 field_screen=page;field_confirm=0;if(page==3)roster_page=0;field_message[0]=0;
#ifndef __ANDROID__
 SDL_SetRelativeMouseMode((!page&&focused&&!inv&&!chat_open&&!iso_enabled)?SDL_TRUE:SDL_FALSE);
#endif
#ifdef __ANDROID__
 moving=looking=hitting=jumping_touch=0;move_x=move_y=0;
#endif
}
static void field_reset(void){
 field_screen=field_confirm=0;field_message[0]=0;field_busy_until=field_at_rev=0;
}
static void field_response(const char *msg){
 field_busy_until=0;snprintf(field_message,sizeof(field_message),"%s",msg);
}
static int field_busy(void){
 if(field_busy_until&&(SDL_GetTicks64()>=field_busy_until||state.field.rev>field_at_rev)){
  field_busy_until=0;
 }
 return field_busy_until!=0;
}
static void field_send(int kind,VFFieldCard c){
 if(!c.id||field_busy())return;
 if(kind==VA_FIELD_CANCEL&&field_confirm!=c.id){
  field_confirm=c.id;
  snprintf(field_message,sizeof(field_message),"При отмене текущий прогресс пропадёт.");
  return;
 }
 field_confirm=0;field_message[0]=0;
 char msg[VF_TEXT]={0};
 if(!mode_action(kind,vf_field_id(c.id),0,0,msg)){field_response(msg);return;}
 if(zone==1){
  vf_state(&state);
  if(kind==VA_FIELD_CLAIM)field_response("Зачтено. Отметка появилась в журнале.");
  return;
 }
 field_at_rev=state.field.rev;
 field_busy_until=SDL_GetTicks64()+9000;
}
static void field_hud(void){
 if(!state.field.active.id||inv||field_screen)return;
 VFFieldCard c=state.field.active;
 char line[112];snprintf(line,sizeof(line),"%s  %d / %d",orders[c.id].title,c.count,c.goal);
 rect(15,129,305,24,0xe2263a2d);rect(15,129,2,24,0xffe4c57f);
 label(22,133,line,0xfff6e1aa,1,36);
}
static void field_button(int x,int y,int w,const char *title,int main,int enabled){
 uint32_t bg=enabled?(main?0xffd7b76c:0xff29443e):0xff39453a;
 uint32_t ink=enabled?(main?0xff182a1f:0xfff4eed7):0xffa1a599;
 rect(x,y,w,31,0xff708574);rect(x+1,y+1,w-2,29,bg);
 label(x+8,y+7,title,ink,1,w/8-2);
}
static void field_draw(void){
 const VFField *f=&state.field;
 rect(0,0,WW,WH,0xbc101d19);
 if(field_screen==1){
  rect(244,127,472,358,0xff708574);rect(245,128,470,356,0xff172e29);
  label(269,152,"ПАУЗА",0xfff4eed7,2,22);
  field_button(267,202,426,"Продолжить",1,1);
  field_button(267,251,426,"Полевые поручения",0,f->available);
  field_button(267,300,426,"Выйти в меню",0,1);
  if(zone==4)field_button(267,349,426,"Игроки в мире / PvP",0,1);
  field_button(267,398,426,"Настройки",0,1);
  field_button(267,439,426,"Управление и HUD",0,1);
  return;
 }
 if(field_screen==4){
  rect(164,35,632,470,0xff708574);rect(165,36,630,468,0xff172e29);
  label(182,53,"УПРАВЛЕНИЕ И HUD",0xfff4eed7,2,33);
  static const char *const lines[]={
   "WASD — движение; дважды W — бег",
   "Space — прыжок; Shift — присесть",
   "ЛКМ — добыть / ударить; ПКМ — использовать / поставить",
   "1–9 — горячая панель; E — рюкзак; Q — выбросить",
   "T / Enter — чат / команды; J — журнал; H — подробный HUD",
   "F1 — настройки; F6/F8/F9 — виды / экономный 3D",
   "На телефоне используй экранные кнопки, тяни палец для обзора.",
   "В изометрии движение по экрану; укажи грань блока.",
   "Пауза не останавливает мир. AFK через 30 секунд без ввода:",
   "голод и урон приостановлены до первого действия."
  };
  for(int i=0;i<10;i++)label(182,104+i*32,lines[i],0xffe5e8ce,1,75);
  field_button(182,456,190,"Назад к паузе",0,1);
  return;
 }
 if(field_screen==3){
  rect(220,22,520,496,0xff708574);rect(221,23,518,494,0xff172e29);
  char line[96];snprintf(line,sizeof(line),"В мире: %d",state.player_count);
  label(238,40,line,0xfff4eed7,2,26);
  field_button(237,76,486,state.pvp?"PvP: вкл.  (отключить)":"PvP: выкл.  (включить)",0,1);
  int pages=(state.roster_count+9)/10;if(pages<1)pages=1;
  if(roster_page>=pages)roster_page=pages-1;
  for(int i=0;i<10&&roster_page*10+i<state.roster_count;i++){
   const VFRoster *row=&state.roster[roster_page*10+i];
   int y=119+i*31;
   rect(237,y,486,28,0xff263a2d);
   label(245,y+5,row->name,0xffe5e8ce,1,34);
   label(570,y+5,row->depths?"Нижний мир":"Поверхность",0xffe5e8ce,1,18);
  }
  snprintf(line,sizeof(line),"%d / %d",roster_page+1,pages);
  label(449,449,line,0xfff4eed7,1,12);
  field_button(237,475,150,"Назад",0,1);
  field_button(410,475,100,"<",0,roster_page>0);
  field_button(523,475,100,">",0,roster_page+1<pages);
  return;
 }
 rect(220,22,520,496,0xff708574);rect(221,23,518,494,0xff172e29);
 label(238,40,"Полевые поручения",0xfff4eed7,2,26);
 field_button(683,37,39,"X",0,1);
 const char *rank=f->marks>=7?"Старший дозорный":f->marks>=3?"Следопыт":f->marks?"Участник дозора":"Новый участник";
 char text[112];
 snprintf(text,sizeof(text),"День %d  ·  %s  ·  Отметок: %d",f->day,rank,f->marks);
 rect(237,76,486,27,0xff263a2d);rect(237,76,2,27,0xffe6bd70);
 label(245,82,text,0xffe5e8ce,1,58);
 int busy=field_busy(),active=f->active.id!=VF_F_NONE;
 for(int i=0;i<(active?1:3);i++){
  VFFieldCard c=active?f->active:f->board[i];
  if(!c.id)continue;
  int y=110+i*109;
  rect(237,y,486,active?151:104,active?0xffe3c272:0xff68735b);
  rect(238,y+1,484,active?149:102,active?0xff24372c:0xff1a2e27);
  label(247,y+5,orders[c.id].title,0xfff5e1ab,1,55);
  label(247,y+23,orders[c.id].line,0xffd4dfca,1,57);
  label(247,y+38,orders[c.id].details,0xffd4dfca,1,57);
  const char *supply=c.supply==VF_FS_TORCH?"факел":c.supply==VF_FS_BREAD?"хлеб":c.supply==VF_FS_BANDAGE?"бинт":NULL;
  if(supply)snprintf(text,sizeof(text),"+1 отметка · первые припасы: %d × %s",c.supply_count,supply);
  else snprintf(text,sizeof(text),"+1 отметка");
  label(247,y+54,text,0xffcadbb8,1,58);
  if(active){
   snprintf(text,sizeof(text),"%s · %d / %d",c.count>=c.goal?"Готово":"Прогресс",c.count,c.goal);
   label(247,y+72,text,0xfff3e7c1,1,56);
   rect(247,y+89,465,6,0xff354735);rect(247,y+89,465*c.count/c.goal,6,0xffe2c36d);
   field_button(247,y+106,175,"Забрать отметку",1,!busy&&!f->claimed&&c.count>=c.goal);
   field_button(429,y+106,126,field_confirm==c.id?"Да, отменить":"Отменить",0,!busy);
   if(field_confirm==c.id)field_button(562,y+106,127,"Оставить",0,!busy);
  }else field_button(247,y+69,176,"Взять поручение",1,!busy&&!f->claimed);
 }
 if(field_message[0]){rect(237,442,486,26,0xff473c25);label(246,447,field_message,0xfffae3a9,1,57);}
 else if(f->claimed)label(246,447,"Сегодня отметка уже получена",0xfffae3a9,1,57);
 else if(busy)label(246,447,"Жду ответ комнаты",0xfffae3a9,1,57);
 field_button(237,475,193,"Назад",0,1);
}
static int field_click(int x,int y){
 /* 1 continue UI, 2 leave the game; no network writes outside card actions. */
 if(field_screen==1){
  if(x<267||x>=693)return 1;
  if(y>=202&&y<233)field_screen_set(0);
  else if(y>=251&&y<282&&state.field.available)field_screen_set(2);
  else if(y>=300&&y<331)return 2;
  else if(zone==4&&y>=349&&y<380)field_screen_set(3);
  else if(y>=398&&y<429)settings_open(1);
  else if(y>=439&&y<470)field_screen_set(4);
  return 1;
 }
 if(field_screen==4){if(x>=182&&x<372&&y>=456&&y<487)field_screen_set(1);return 1;}
 if(field_screen==3){
  if(y>=76&&y<107&&x>=237&&x<723)action(VA_PVP,NULL,!state.pvp,0);
  if(y>=475&&y<506){
   if(x>=237&&x<387)field_screen_set(1);
   else if(x>=410&&x<510&&roster_page>0)roster_page--;
   else if(x>=523&&x<623&&(roster_page+1)*10<state.roster_count)roster_page++;
  }
  return 1;
 }
 if((x>=683&&x<722&&y>=37&&y<68)||(x>=237&&x<430&&y>=475&&y<506)){field_screen_set(1);return 1;}
 const VFField *f=&state.field;
 if(!f->available||field_busy())return 1;
 if(f->active.id){
  VFFieldCard c=f->active;
  if(y>=216&&y<247){
   if(x>=247&&x<422&&!f->claimed&&c.count>=c.goal)field_send(VA_FIELD_CLAIM,c);
   else if(x>=429&&x<555)field_send(VA_FIELD_CANCEL,c);
   else if(x>=562&&x<689){field_confirm=0;field_message[0]=0;}
  }
 }else if(!f->claimed&&x>=247&&x<423){
  for(int i=0;i<3;i++){int top=179+i*109;if(y>=top&&y<top+31)field_send(VA_FIELD_ACCEPT,f->board[i]);}
 }
 return 1;
}
