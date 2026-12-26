/* Field compass for the native land generator. V6 persists the active marker
   and a bounded list of visited places, without relying on UI state. */
#define NATIVE_MARKS VF_JOURNAL_MARKS
static Place route, explored_marks[NATIVE_MARKS];
static int explored_count;
static int same_place(Place a,Place b){return a.valid&&b.valid&&a.kind==b.kind&&a.x==b.x&&a.z==b.z&&a.y==b.y;}
static double route_distance(Place a){return hypot(a.x+.5-p.x,a.z+.5-p.z);}
static int marked(Place a){
 for(int i=0;i<explored_count;i++)if(same_place(explored_marks[i],a))return 1;
 return 0;
}
static const char *route_name(Place a){return a.kind==GEOOBS?"Обсерватория":a.kind==NL_CAMP?"Лагерь":"Поселение";}
static void route_tick(void){
 if(!route.valid||in_depths())return;
 if(world_gen==2?!nl_arrived(route,p.x,p.y,p.z):
    fabs(route.y+1-p.y)>12||route_distance(route)>(route.kind==GEOVILLAGE?27:14))return;
 int revisited=marked(route);
 if(!revisited){
  if(explored_count==NATIVE_MARKS){memmove(explored_marks,explored_marks+1,(NATIVE_MARKS-1)*sizeof(Place));explored_count--;}
  explored_marks[explored_count++]=route;
 }
 char note[VF_TEXT];snprintf(note,sizeof(note),"%s: %s",revisited&&world_gen==2?"Ты у ориентира":"Ориентир отмечен",route_name(route));
 solo_tell(note,3);route.valid=0;
}
static int route_use(char *msg){
 if(!world_gen||in_depths())return reply(msg,"Компас работает на поверхности нового мира");
 if(route.valid){route.valid=0;solo_tell("Маршрут сброшен",2.5);return reply(msg,NULL);}
 if(world_gen==2){
  route=nl_nearest(&parity_world,p.x,p.z,0,explored_marks,explored_count);
  if(!route.valid)return reply(msg,"Нет новых ориентиров в радиусе 380 блоков");
  solo_tell(route_name(route),2.5);route_tick();return reply(msg,NULL);
 }
 int x=(int)floor(p.x),z=(int)floor(p.z);double cutoff=380;
 for(int i=nfdiv(x-380,GEOSIZE);i<=nfdiv(x+380,GEOSIZE);i++)
 for(int j=nfdiv(z-380,GEOSIZE);j<=nfdiv(z+380,GEOSIZE);j++){
  Place a=choose_site(i,j);if(!a.valid||!world_coord(a.x,a.z)||marked(a))continue;
  double d=route_distance(a);if(d>=cutoff)continue;
  route=a;cutoff=d;
 }
 if(!route.valid)return reply(msg,"Нет новых ориентиров в радиусе 380 блоков");
 solo_tell(route_name(route),2.5);route_tick();return reply(msg,NULL);
}
static void route_id(Place a,char out[48]){
 snprintf(out,48,"%s:%d:%d:%d",vf_journal_kind(a.kind),a.x,a.y,a.z);
}
static int route_return(const char *id,char *msg){
 if(in_depths()&&world_gen!=2)return reply(msg,"Компас не работает в Глубинах");
 if(!explored_count)return reply(msg,"Нет отмеченных ориентиров");
 int found=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,"survey_compass"))found=1;
 if(!found)return reply(msg,"Для возврата нужен полевой компас");
 int matched=explored_count-1;
 if(id&&*id){
  char candidate[48];for(;matched>=0;matched--){
   route_id(explored_marks[matched],candidate);if(!strcmp(candidate,id))break;
  }
  if(matched<0)return reply(msg,"Этого ориентира нет в журнале");
 }
 route=explored_marks[matched];
 char note[VF_TEXT];snprintf(note,sizeof(note),"Обратный маршрут: %s",route_name(route));
 solo_tell(note,2.5);if(world_gen==2)route_tick();return reply(msg,NULL);
}
static int write_place(FILE *f,Place a){
 return fprintf(f,"%d %d %d %d\n",a.x,a.y,a.z,a.kind)>=0;
}
static int save_routes(FILE *f){
 if(fprintf(f,"%d %d\n",route.valid,explored_count)<0)return 0;
 if(route.valid&&!write_place(f,route))return 0;
 for(int i=0;i<explored_count;i++)if(!write_place(f,explored_marks[i]))return 0;
 return 1;
}
static int read_place(FILE *f,Place *a){
 if(fscanf(f,"%d %d %d %d",&a->x,&a->y,&a->z,&a->kind)!=4||
    (a->kind!=GEOVILLAGE&&a->kind!=GEOOBS&&!(world_gen==2&&a->kind==NL_CAMP))||!world_coord(a->x,a->z)||depth_x(a->x)||a->y<1||a->y>=64)return 0;
 a->valid=1;return 1;
}
static int load_routes(FILE *f){
 int r=0;
 if(fscanf(f,"%d %d",&r,&explored_count)!=2||r<0||r>1||explored_count<0||explored_count>NATIVE_MARKS)return 0;
 if(r&&!read_place(f,&route))return 0;
 for(int i=0;i<explored_count;i++)if(!read_place(f,&explored_marks[i]))return 0;
 return 1;
}
