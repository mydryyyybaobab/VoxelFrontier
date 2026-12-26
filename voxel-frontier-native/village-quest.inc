/* Save this alongside the world and bag, not in an independent sidecar.
   The player may bring existing materials; reward is a trade, not free loot.
   Only one quest completion per in-game day and one active giver at a time. */
static VFQuestSave village_quest;
static int quest_day_at(double t){return isfinite(t)&&t>=0?1+(int)fmin(floor(t/600.),1e9):1;}
static void quest_clear(void){village_quest.role=village_quest.x=village_quest.z=0;}
static int quest_giver(int *x,int *z){
 if(!trader_valid()||in_depths())return 0;
 int role=mobs[trade_actor].kind;
 if(!vf_quest_def(role).goal)return 0;
 if(world_gen&&resident_site.valid){*x=resident_site.x;*z=resident_site.z;}
 else{*x=(int)floor(mobs[trade_actor].x);*z=(int)floor(mobs[trade_actor].z);}
 return role;
}
static VFQuest quest_view(void){
 VFQuest q={.available=1,.day=field_solo_day(),.completed=village_quest.completed,
  .active=village_quest.role,.x=village_quest.x,.z=village_quest.z};
 q.claimed=village_quest.claimed_day>=q.day;
 int x=0,z=0;
 q.offer=quest_giver(&x,&z);
 q.return_here=q.active&&q.active==q.offer&&q.x==x&&q.z==z;
 VFQuestDef d=vf_quest_def(q.active);
 if(d.cost){for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,d.cost))q.progress+=p.bag[i].count;
  if(q.progress>d.goal)q.progress=d.goal;}
 return q;
}
static int quest_action(int action,char *msg){
 VFQuest q=quest_view();
 if(action==VA_QUEST_CANCEL){if(!q.active)return reply(msg,"Нет активного поручения");quest_clear();return reply(msg,NULL);}
 if(action==VA_QUEST_ACCEPT){
  if(q.active)return reply(msg,"Уже есть поручение жителя");
  if(q.claimed||q.completed>=99999)return reply(msg,"Сегодня награда уже получена");
  int x=0,z=0,role=quest_giver(&x,&z);if(!role)return reply(msg,"Подойди к жителю");
  village_quest.role=role;village_quest.x=x;village_quest.z=z;solo_tell("Поручение жителя принято",3);return reply(msg,NULL);
 }
 if(action!=VA_QUEST_DELIVER||!q.active)return reply(msg,"Нет активного поручения");
 if(!q.return_here)return reply(msg,"Вернись к жителю, выдавшему поручение");
 if(q.claimed||q.completed>=99999)return reply(msg,"Сегодня награда уже получена");
 VFQuestDef d=vf_quest_def(q.active);
 VFStack tmp[VF_SLOTS];memcpy(tmp,p.bag,sizeof(tmp));
 if(!consume(tmp,d.cost,d.goal))return reply(msg,"Не хватает материалов");
 if(!store(tmp,"emerald",d.reward))return reply(msg,"Нет места для награды");
 memcpy(p.bag,tmp,sizeof(tmp));village_quest.completed++;village_quest.claimed_day=q.day;quest_clear();
 solo_tell("Поручение жителя выполнено",3);return reply(msg,NULL);
}
static int quest_nonempty(VFQuestSave q){return q.role||q.completed;}
static int quest_write(FILE *f){
 if(!quest_nonempty(village_quest))return 1;
 return vf_quest_saved_valid(village_quest,field_solo_day())&&
  fprintf(f,"VQST1 %d %d %d %d %d\n",village_quest.role,village_quest.x,village_quest.z,
          village_quest.claimed_day,village_quest.completed)>0;
}
static int quest_read(FILE *f){
 char marker[8];int rc=fscanf(f,"%7s",marker);
 if(rc==EOF)return feof(f)&&!ferror(f);
 if(rc!=1||strcmp(marker,"VQST1"))return 0;
 long long v[5];
 for(int i=0;i<5;i++)if(fscanf(f,"%12lld",v+i)!=1||v[i]<INT32_MIN||v[i]>INT32_MAX)return 0;
 VFQuestSave q={(int)v[0],(int)v[1],(int)v[2],(int)v[3],(int)v[4]};
 if(!vf_quest_saved_valid(q,field_solo_day())||fscanf(f,"%7s",marker)!=EOF||ferror(f))return 0;
 village_quest=q;return 1;
}
