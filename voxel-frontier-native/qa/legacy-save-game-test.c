#include "legacy-save-game.h"
#include <assert.h>
#include <stdio.h>
static size_t read_fixture(const char *dir,const char *name,char *data,size_t cap){
 char path[512];int n=snprintf(path,sizeof(path),"%s/%s.json",dir,name);assert(n>0&&(size_t)n<sizeof(path));
 FILE *f=fopen(path,"rb");assert(f);
 size_t len=fread(data,1,cap,f);assert(feof(f)&&!ferror(f));fclose(f);return len;
}
static void bad(const char *json,size_t n){
 LGGame g={.time=1234};
 assert(!lg_parse(json,n,&g)&&g.time==1234&&g.world.seed==0&&!g.players.data);
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 char data[30000];
 LGGame g={0};
 size_t n=read_fixture(argv[1],"detailed",data,sizeof(data));
 assert(lg_parse(data,n,&g));
 assert(g.time==342.375&&g.world.seed==UINT32_MAX&&g.world.gen==14&&g.world.spruce&&g.world.cave_layout==3);
 assert(g.players.len==1&&g.chests.len==1&&g.crops.len==1&&g.kilns.len==1&&g.drops.len==1);
 const LGPlayer *p=g.players.data;
 assert(strcmp(p->name,"Искра")==0&&p->pos.x==-25.75&&p->pos.y==25.125&&p->pos.z==-21.5);
 assert(p->hp==16.5&&p->food==13.25&&p->oxygen==17.75&&p->bandage_wait==0.125);
 assert(p->critical&&p->pvp&&p->crouching&&!p->has_depths);
 assert(p->survival.version==1&&p->survival.wood&&p->survival.fire&&p->survival.iron&&p->survival.deaths==2);
 assert(p->has_survey&&p->survey.x==224&&p->survey.y==29&&!strcmp(p->survey.kind,"station")&&p->survey_log.len==2);
 const LGMark *m=p->survey_log.data;
 assert(!strcmp(m[0].kind,"camp")&&m[0].z==-17&&!strcmp(m[1].kind,"station"));
 assert(p->has_orders&&p->orders.rev==UINT64_MAX&&p->orders.cells.len==2&&!strcmp(p->orders.id,"torches"));
 assert(p->orders.marks==12&&p->orders.claimed_day==-1&&p->orders.first_supply==5);
 assert(!strcmp(p->bag[0].id,"iron_pick")&&p->bag[0].n==1&&p->bag[0].dur==147);
 assert(!p->bag[17].id[0]&&!strcmp(p->bag[35].id,"torch")&&p->bag[35].n==9);
 const LGChest *ch=g.chests.data;const LGKiln *ki=g.kilns.data;const LGCrop *cr=g.crops.data;const LGDrop *d=g.drops.data;
 assert(ch->x==-24&&ch->y==25&&ch->z==-22&&ch->bag[17].n==3);
 assert(ki->x==-20&&ki->y==26&&ki->z==-24&&!strcmp(ki->input.id,"iron_ore")&&ki->fuel.n==2&&ki->output.n==3);
 assert(ki->burn==1.125&&ki->progress==7.875&&cr->remaining==43.25);
 assert(!strcmp(d->item,"stone_pick")&&d->n==1&&d->dur==44&&d->age==9.125&&d->vy==-0.75);
 assert(!lg_has_depths_activity(&g)&&lg_depths_layout(&g)==2);lg_dispose(&g);
 for(size_t i=0;i<n;i+=29)bad(data,i);
 bad(data,n-1);
 const char *yes[]={"history","player","chest","kiln","crop","drop"};
 for(size_t i=0;i<sizeof(yes)/sizeof(*yes);i++){
  n=read_fixture(argv[1],yes[i],data,sizeof(data));assert(lg_parse(data,n,&g));
  assert(lg_has_depths_activity(&g)&&lg_depths_layout(&g)==1);
  if(!i){p=g.players.data;assert(p->has_depths&&p->depths.has_return&&p->depths.return_yaw==1.25&&p->depths.has_checkpoint&&p->depths.fortress_checkpoint.x==4192);}
  lg_dispose(&g);
 }
 n=read_fixture(argv[1],"pinned",data,sizeof(data));assert(lg_parse(data,n,&g));
 assert(lg_has_depths_activity(&g)&&lg_depths_layout(&g)==2);lg_dispose(&g);
 n=read_fixture(argv[1],"virgin",data,sizeof(data));assert(lg_parse(data,n,&g));
 assert(!g.players.len&&!g.drops.len&&!lg_has_depths_activity(&g));lg_dispose(&g);
 n=read_fixture(argv[1],"border",data,sizeof(data));assert(lg_parse(data,n,&g));
 assert(!lg_has_depths_activity(&g));lg_dispose(&g);
 const char *small="{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"synthetic\":{\"name\":\"A\\u0411\\uD83D\\uDE00\",\"depths\":null,\"survey\":null}}}";
 assert(lg_parse(small,strlen(small),&g));p=g.players.data;assert(g.players.len==1&&!p->has_depths&&!p->has_survey&&!strcmp(p->name,"AБ😀"));lg_dispose(&g);
 const char *invalid[]={
  "{}", "{\"world\":null}", "{\"world\":{\"seed\":0,\"gen\":14},\"time\":1e700}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"p\":{\"name\":\"\\u0000\"}}}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"p\":{\"name\":\"\\uD83D\"}}}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"p\":{\"bag\":[{}]}}}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"p\":{\"bag\":[],\"name\":42}}}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"players\":{\"p\":{\"fieldOrders\":{\"rev\":18446744073709551616}}}}",
  "{\"world\":{\"seed\":0,\"gen\":14},\"kilns\":[{\"progress\":0,\"progress\":1}]}",
 };
 for(size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++)bad(invalid[i],strlen(invalid[i]));
 puts("Go game snapshot projection: player, inventory, journal, orders, chest, kiln, crop, drop and standalone Depths evidence passed.");
}
