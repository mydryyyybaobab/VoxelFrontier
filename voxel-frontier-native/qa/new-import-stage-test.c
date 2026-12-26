/* One extra TU compiles the handoff beside the unmodified solo include chain. */
#include "../solo.c"
#include "../new-import.inc"
#include <assert.h>
static int test_write(void *ctx,const void *p,size_t n){return fwrite(p,1,n,ctx)==n;}
static int test_read(void *ctx,void *p,size_t n){FILE *f=ctx;size_t r=fread(p,1,n,f);return ferror(f)?-1:(int)r;}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *in=fopen(argv[1],"rb");assert(in);
 char buf[65536];size_t n=fread(buf,1,sizeof(buf),in);assert(feof(in));fclose(in);
 LGGame g={0};assert(lg_parse(buf,n,&g));
 FILE *stage=tmpfile();assert(stage&&li_export_stream(test_write,stage,&g,0)&&!fseek(stage,0,SEEK_SET));
 LIArchive a={0};assert(li_import_stream(test_read,stage,&a));fclose(stage);
 NIStage *prepared=NULL;
 char msg[VF_TEXT];
 LGChest *ch=a.game.chests.data;LGPlayer *profile=a.game.players.data;
 ch[0].bag[35]=(LGStack){.id="coal",.n=1};
 assert(!ni_prepare(&a,&prepared,msg)&&!prepared&&p.seed==0&&container_count==0&&!on);
 ch[0].bag[35]=(LGStack){0};
 profile[0].pos.y=48.01;
 assert(!ni_prepare(&a,&prepared,msg)&&!prepared&&!on);
 profile[0].pos.y=49.01;
 assert(ni_prepare(&a,&prepared,msg)&&prepared&&p.seed==0&&container_count==0&&!on);
 assert(prepared->base.world.depths_legacy&&prepared->base.world.villages.gen==14);
 assert(prepared->order_id==VF_F_GARDEN&&prepared->order_cells==1&&prepared->order_points[0].x==106);
 assert(prepared->survival.deaths==5&&!strcmp(prepared->display_name,"Искра"));
 assert(ni_apply(prepared)&&!on&&p.seed==42&&world_gen==2&&p.hp==16.5&&p.food==13.25&&p.time==322.25);
 assert(parity_world.depths_legacy&&parity_world.villages.gen==14&&ni_realm(&parity_world).legacy);
 assert(block(104,49,100)==31&&block(105,49,100)==14&&block(106,49,100)==35);
 assert(ni_base_edited(prepared,104,49,100)&&!ni_base_edited(prepared,107,49,100)&&wet_count==3);
 assert(!strcmp(p.bag[0].id,"wood_pick")&&p.bag[0].durability==29&&p.bag[35].count==12);
 assert(container_count==2&&containers[0].bag[26].count==32&&containers[1].fuel==16.5&&containers[1].bag[0].count==6);
 assert(ncrops==1&&crops[0].grows==356.75&&drop_count==1&&drops[0].born==301&&drops[0].item.count==7);
 assert(nd_progress.visited&&nd_progress.discovered&&nd_progress.has_back&&nd_progress.yaw==.5);
 assert(route.valid&&route.kind==GEOOBS&&explored_count==1&&explored_marks[0].kind==NL_CAMP);
 assert(field_solo.rev==37&&field_solo.marks==12&&field_solo.ncells==1&&bandage_at==324.75&&fabs(airless-1.2)<1e-12);
 parity_setup(184763);ni_dispose(prepared);li_dispose(&a);lg_dispose(&g);
 puts("Native import stage: actual Go archive, strict preflight, exact runtime mapping and legacy routing flag; no save opened.");
}
