/* Read every earlier save version without changing bytes until explicit save.
 * Synthetic forms copied from the authoritative on-disk parsers, not personal worlds. */
#include "../solo.c"
#include <assert.h>
static uint64_t sum_file(const char *path){
 FILE *f=fopen(path,"rb");assert(f);NIStream s=ni_stream(f);uint8_t b[1024];
 while(ni_read_file(&s,b,sizeof(b))>0){}
 assert(feof(f)&&!ferror(f)&&!fclose(f));return s.hash;
}
static void old_fixture(const char *path,int v){
 FILE *f=fopen(path,"wb");assert(f);
 fprintf(f,"VF-C-%d 1234 100.5 59.01 100.5 322.5 17 14 2\n",v);
 if(v>=4)fprintf(f,"%d 2\n",v==8?2:0);
 fputs("100 58 100 3\n101 59 100 31\n",f);
 fputs("stone_pick 1 77\n",f);
 for(int i=1;i<VF_SLOTS;i++)fputs("- 0 0\n",f);
 if(v>=2){
  fputs("1\n101 59 100 31 0 0\ncoal 9 0\n",f);
  for(int i=1;i<27;i++)fputs("- 0 0\n",f);
 }
 if(v>=3)fputs("0 0 0\n0 0 0 0\n0 0 0 0\n0 0 0 0\n",f);
 if(v>=5)fputs(v==8?"0 0 0 0 0 0 0 0 0 0\n":"0 0 0 0 0 0\n",f);
 if(v>=6)fputs("0\n0 0\n",f);
 if(v>=7)fputs("0 0 0 0 0 0 0 0 0\n",f);
 assert(!fclose(f));
}
static void made_path(char *path,size_t cap,const char *dir,int v){
 int n=snprintf(path,cap,"%s/native-%d.txt",dir,v);assert(n>0&&(size_t)n<cap);
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 char path[512],msg[VF_TEXT],next[512],base[512];
 for(int v=1;v<=8;v++){
  made_path(path,sizeof(path),argv[1],v);old_fixture(path,v);uint64_t before=sum_file(path);
  assert(vf_open_existing(path,msg)&&sum_file(path)==before);
  VFState state;vf_state(&state);
  assert(state.seed==1234&&state.x==100.5&&state.y==59.01&&state.hp==17&&state.food==14);
  assert(!strcmp(state.bag[0].id,"stone_pick")&&state.bag[0].durability==77);
  assert((v==8)==(state.world_gen==2));
  assert(edit_count==2&&block(101,59,100)==CHEST&&container_count==(v>=2));
  if(v>=2)assert(containers[0].bag[0].count==9);
  assert(vf_close(msg));
  assert(vf_open_existing(path,msg));vf_state(&state);
  assert(block(101,59,100)==CHEST&&state.bag[0].durability==77&&state.hp==17);
  assert(container_count==(v>=2)&&vf_close(msg));
 }
 made_path(path,sizeof(path),argv[1],8);uint64_t keep=sum_file(path);
 int n=snprintf(base,sizeof(base),"%s/surface.txt",argv[1]);assert(n>0&&(size_t)n<sizeof(base));
 assert(vf_create_world(base,1234,next,sizeof(next),msg));
 VFState fresh;vf_state(&fresh);
 assert(fresh.world_gen==2&&fresh.seed==1234&&!edit_count&&!container_count&&!fresh.bag[0].count);
 assert(strcmp(path,next)&&vf_close(msg)&&sum_file(path)==keep);
 puts("Native V1-V8: all eight synthetic historical formats read without writes, then survive explicit save/reopen; new world remains independent.");
}
