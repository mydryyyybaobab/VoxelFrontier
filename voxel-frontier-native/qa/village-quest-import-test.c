#include "../solo.c"
#include <assert.h>
static void sums(const char *name,uint64_t *hash){FILE *f=fopen(name,"rb");assert(f);NIStream st=ni_stream(f);unsigned char b[4096];while(ni_read_file(&st,b,sizeof(b))>0){}assert(feof(f)&&!ferror(f));fclose(f);*hash=st.hash;}
int main(int argc,char **argv){
 assert(argc==3);char *src=argv[1],*dest=argv[2],msg[VF_TEXT],base[2100];snprintf(base,sizeof(base),"%s.vfbase",dest);
 uint64_t before,after,immutable,now;sums(src,&before);
 if(!vf_import_go(src,dest,0,msg)){fprintf(stderr,"%s\n",msg);return 1;}
 sums(base,&immutable);assert(vf_open_existing(dest,msg));
 assert(village_quest.role==8&&village_quest.x==63&&village_quest.z==63&&village_quest.completed==2&&village_quest.claimed_day==1);
 assert(vf_action(VA_QUEST_CANCEL,NULL,0,0,msg)&&vf_close(msg)&&vf_open_existing(dest,msg));
 assert(!village_quest.role&&village_quest.completed==2&&village_quest.claimed_day==1&&vf_close(msg));
 sums(src,&after);sums(base,&now);assert(before==after&&immutable==now);
 puts("Imported Go quest into V9, canceled and preserved reputation; source and immutable companion unchanged.");
}
