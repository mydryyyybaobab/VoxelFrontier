/* Native modern preset persistence, old world and corrupt header safeguards. */
#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static unsigned char expected[9][VF_CHUNK],actual[VF_CHUNK];static char msg[VF_TEXT];
static uint64_t filehash(const char *p){FILE *f=fopen(p,"rb");assert(f);uint64_t h=UINT64_C(14695981039346656037);int c;while((c=fgetc(f))!=EOF)h=(h^(unsigned)c)*UINT64_C(1099511628211);assert(!ferror(f));fclose(f);return h;}
static void grab(void){for(int j=0;j<9;j++)assert(vf_chunk(j%3-1,j/3-1,expected[j]));}
static void same(void){for(int j=0;j<9;j++)assert(vf_chunk(j%3-1,j/3-1,actual)&&!memcmp(actual,expected[j],sizeof actual));}
static void header(const char *file,const char *magic){char q[16];FILE *f=fopen(file,"r");assert(f&&fscanf(f,"%15s",q)==1&&!strcmp(q,magic));fclose(f);}
int main(int argc,char **argv){
 assert(argc==2);char base[2048],first[2048],second[2048],classic[2048],bad[2048];assert(snprintf(base,sizeof base,"%s/world",argv[1])>0);
 assert(vf_create_classic_world(base,6042,classic,sizeof classic,msg));assert(parity_world.villages.gen==14);grab();assert(vf_close(msg));header(classic,"VF-C-8");uint64_t old=filehash(classic);
 assert(vf_create_world(base,6042,first,sizeof first,msg));assert(world_gen==2&&parity_world.villages.gen==15&&p.seed==6042&&edit_count==0&&p.y>=24&&hypot(p.x,p.z)<30);
 int different=0;for(int j=0;j<9;j++){assert(vf_chunk(j%3-1,j/3-1,actual));different+=memcmp(actual,expected[j],sizeof actual)!=0;}assert(different>0);grab();
 assert(vf_close(msg));header(first,"VF-C-10");uint64_t newhash=filehash(first);
 assert(vf_create_world(base,6042,second,sizeof second,msg)&&strcmp(first,second));same();assert(vf_close(msg));
 assert(vf_open_existing(first,msg)&&parity_world.villages.gen==15&&filehash(first)==newhash);same();int x=(int)floor(p.x)+6,z=(int)floor(p.z),y=45;assert(put(x,y,z,8)&&loot_item("log",3));assert(vf_close(msg));
 assert(vf_open_existing(first,msg)&&parity_world.villages.gen==15&&block(x,y,z)==8);assert(p.bag[0].count==3&&!strcmp(p.bag[0].id,"log"));assert(vf_close(msg));
 assert(vf_open_existing(second,msg)&&parity_world.villages.gen==15&&edit_count==0);same();assert(vf_close(msg));
 assert(filehash(classic)==old);assert(vf_open_existing(classic,msg)&&parity_world.villages.gen==14&&filehash(classic)==old);grab();assert(vf_close(msg));
 assert(vf_open_existing(classic,msg)&&parity_world.villages.gen==14);same();assert(vf_close(msg));header(classic,"VF-C-8");
 VFWorldEntry e[8];assert(vf_list_worlds(base,e,8,msg)==3);int balanced=0;for(int i=0;i<3;i++){assert(e[i].seed_known&&e[i].seed==6042);balanced+=e[i].balanced;}assert(balanced==2);
 assert(snprintf(bad,sizeof bad,"%s/bad-save",argv[1])>0);FILE *in=fopen(first,"rb"),*out=fopen(bad,"wb");assert(in&&out);char line[512];int replaced=0;while(fgets(line,sizeof line,in)){if(!strcmp(line,"VGEN1 15\n")){strcpy(line,"VGEN1 16\n");replaced++;}assert(fputs(line,out)>=0);}assert(!ferror(in)&&!fclose(in)&&!fclose(out)&&replaced==1);uint64_t malformed=filehash(bad);assert(!vf_open_existing(bad,msg)&&filehash(bad)==malformed);assert(!on);
 puts("Balance save gate: distinct native preset, identical seed chunks, independent saves, edit/inventory persistence, old Gen14 unchanged, world picker marker, unknown preset refused read-only.");return 0;
}
