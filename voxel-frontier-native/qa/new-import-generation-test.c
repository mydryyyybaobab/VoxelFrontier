#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static void path_for(char *out,size_t cap,const char *dir,const char *tag,const char *ext){
 int n=snprintf(out,cap,"%s/%s.%s",dir,tag,ext);assert(n>0&&(size_t)n<cap);
}
static uint64_t digest_file(const char *path){
 FILE *f=fopen(path,"rb");assert(f);NIStream s=ni_stream(f);uint8_t b[4096];
 while(ni_read_file(&s,b,sizeof(b))>0){}
 assert(feof(f)&&!ferror(f)&&!fclose(f));return s.hash;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 const char *in=argv[1],*out=argv[2];
 char src[512],dst[512],base[512],msg[VF_TEXT],tag[32];int chunks=0;
 for(int gen=7;gen<=14;gen++){
  snprintf(tag,sizeof(tag),"go-%d",gen);
  path_for(src,sizeof(src),in,tag,"json");path_for(dst,sizeof(dst),out,tag,"vfs");
  path_for(base,sizeof(base),out,tag,"vfs.vfbase");
  uint64_t original=digest_file(src);
  assert(vf_import_go(src,dst,0,msg));uint64_t backing=digest_file(base);
  for(int iteration=0;iteration<2;iteration++){
   assert(vf_open_existing(dst,msg));
   assert(world_gen==2&&parity_depth_world().legacy==(gen%2==0));
   assert(p.x==104.5&&p.y==49.01&&p.hp==18&&p.food==11&&p.bag[13].durability==210);
   assert(block(105,49,104)==45);
   char data[512];path_for(data,sizeof(data),in,tag,"txt");
   FILE *f=fopen(data,"rb");assert(f);int x,z,valid;uint64_t expect;
   while(fscanf(f,"%d %d %d %" SCNx64,&x,&z,&valid,&expect)==4){
    uint8_t bytes[16384];memset(bytes,255,sizeof(bytes));
    assert(vf_chunk(x,z,bytes)==valid);
    if(valid){NIStream s=ni_stream(NULL);ni_hash_bytes(&s,bytes,sizeof(bytes));assert(s.hash==expect);chunks++;}
    else for(size_t i=0;i<sizeof(bytes);i++)assert(bytes[i]==255);
   }
   assert(feof(f)&&!fclose(f)&&vf_close(msg)&&digest_file(src)==original&&digest_file(base)==backing);
  }
 }
 const char *const rejected[]={"old-go","future-go","chest-tail","unknown-item","buried-profile","duplicate-profile"};
 for(size_t i=0;i<sizeof(rejected)/sizeof(*rejected);i++){
  const char *tag=rejected[i];
  path_for(src,sizeof(src),in,tag,"json");path_for(dst,sizeof(dst),out,tag,"vfs");
  path_for(base,sizeof(base),out,tag,"vfs.vfbase");
  uint64_t keep=digest_file(src);assert(!vf_import_go(src,dst,0,msg)&&digest_file(src)==keep);
  assert(!vf_open_existing(dst,msg)&&!fopen(base,"rb"));
  path_for(dst,sizeof(dst),out,tag,"vfs.vfnew");assert(!fopen(dst,"rb"));
  path_for(dst,sizeof(dst),out,tag,"vfs.vfbase.new");assert(!fopen(dst,"rb"));
 }
 assert(chunks==112);
 printf("V9 generation matrix: 8 actual Go DiskGame generations, 2 opens each, %d chunk comparisons, 6 lossless safety refusals.\n",chunks);
}
