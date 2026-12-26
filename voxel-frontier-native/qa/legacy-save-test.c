#include "legacy-save-browser.h"
#include <assert.h>
#include <stdio.h>
static size_t load(const char *root,const char *name,char *buf,size_t cap){
 char path[512];
 int n=snprintf(path,sizeof(path),"%s/%s.json",root,name);
 assert(n>0&&(size_t)n<sizeof(path));
 FILE *f=fopen(path,"rb");assert(f);
 size_t read=fread(buf,1,cap,f);assert(feof(f)&&!ferror(f));fclose(f);
 assert(read<cap);return read;
}
static void bad(const char *json,size_t n,int form){
 LVFWorld w={.seed=12345,.gen=7};
 assert(!lvf_parse(json,n,form,&w)&&w.seed==12345&&w.gen==7&&!w.edits&&!w.frozen);
}
static void check_frozen(LVFWorld *w,int x,int z){
 assert(w->frozen_count==1&&w->frozen[0].x==x&&w->frozen[0].z==z);
 for(size_t i=0;i<LVF_FROZEN_BYTES;i++)assert(w->frozen[0].data[i]==(i*31+i/11)%73);
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 char json[30000];
 size_t n=load(argv[1],"raw",json,sizeof(json)-1);json[n]=0;
 LVFWorld w={0};
 assert(lvf_parse(json,n,LVF_RAW_WORLD,&w));
 assert(w.seed==UINT32_MAX&&w.gen==14&&w.spruce&&w.cave_layout==3&&w.depths_layout==2);
 assert(w.survey_redesign&&w.ramp_patch&&!w.other_terrain_fields);
 assert(!lvf_legacy_caves(&w)&&lvf_woven_caves(&w)&&lvf_depths_world_only(&w)==2);
 assert(w.edit_count==3&&w.edits[0].x==-37&&w.edits[0].y==28&&w.edits[0].z==-100&&w.edits[0].block==0);
 assert(w.edits[1].x==4863&&w.edits[1].block==13&&w.edits[2].x==-37&&w.edits[2].block==65);
 check_frozen(&w,-8,13);lvf_dispose(&w);assert(!w.frozen&&!w.edits);
 for(size_t cut=0;cut<n;cut+=109)bad(json,cut,LVF_RAW_WORLD);
 bad(json,n-1,LVF_RAW_WORLD);bad(json,n,LVF_GAME_WORLD);
 char *data=strstr(json,"\"data\":\"");assert(data);data+=8;
 char v=data[0];data[0]='_';bad(json,n,LVF_RAW_WORLD);data[0]=v;
 const size_t last=4*((LVF_FROZEN_BYTES+2)/3)-3;
 v=data[last];data[last]='B';bad(json,n,LVF_RAW_WORLD);data[last]=v;
 static const char *const invalid[]={
  "{\"seed\":1,\"gen\":14,}", "{\"seed\":0,\"gen\":1} true",
  "{\"seed\":4294967296,\"gen\":6}", "{\"seed\":-1,\"gen\":14}",
  "{\"seed\":0,\"gen\":01}", "{\"seed\":0,\"gen\":1e1}", "{\"seed\":0,\"gen\":1.0}",
  "{\"seed\":0,\"gen\":2147483648}", "{\"seed\":12,\"seed\":0,\"gen\":14}",
  "{\"seed\":1,\"gen\":14,\"spri\": truex}", "{\"seed\":false,\"gen\":14}",
  "{\"\\u0073eed\":0,\"gen\":14}", "{\"seed\":0,\"gen\":14,\"frozen\":[{\"x\":0,\"z\":0,\"data\":\"YQ==\"}]}",
  "{\"seed\":0,\"gen\":14,\"edits\":[{\"x\":0,\"z\":0,\"block\":0}]}",
  "{\"seed\":0,\"gen\":14,\"edits\":[{\"x\":0,\"y\":9,\"z\":0,\"block\":256}]}",
  "{\"seed\":0,\"gen\":14,\"future\":{\"a\":[0,,1]}}",
  "{\"seed\":0,\"gen\":14,\"future\":{\"a\":\"\\u00yz\"}}",
  "{\"seed\":0,\"gen\":14,\"future\":\"\xc0\x8a\"}"
 };
 for(size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++)bad(invalid[i],strlen(invalid[i]),LVF_RAW_WORLD);
 n=load(argv[1],"game",json,sizeof(json));
 assert(lvf_parse(json,n,LVF_GAME_WORLD,&w));assert(!w.other_terrain_fields&&w.gen==14&&w.marks[LVF_LEGACY_STATION].count==1&&w.marks[LVF_HARBOR].count==1);
 check_frozen(&w,-8,13);lvf_dispose(&w);bad(json,n,LVF_RAW_WORLD);
 const char *duplicate="{\"world\":{\"seed\":0,\"gen\":14},\"world\":{\"seed\":1,\"gen\":14}}";
 bad(duplicate,strlen(duplicate),LVF_GAME_WORLD);
 n=load(argv[1],"legacy",json,sizeof(json));
 assert(lvf_parse(json,n,LVF_RAW_WORLD,&w));assert(!w.seed&&w.gen==6&&!w.spruce);
 assert(lvf_legacy_caves(&w)&&!lvf_woven_caves(&w)&&lvf_depths_world_only(&w)==1);
 check_frozen(&w,256,-4);lvf_dispose(&w);
 n=load(argv[1],"empty",json,sizeof(json));
 assert(lvf_parse(json,n,LVF_RAW_WORLD,&w));
 assert(w.seed==11&&w.gen==13&&!lvf_legacy_caves(&w)&&!lvf_woven_caves(&w));
 assert(!w.edits&&!w.frozen&&lvf_depths_world_only(&w)==2);lvf_dispose(&w);
 puts("Go terrain snapshot parser: plain/game layouts, world-only cave/Depths flags, binary chunks and malformed-input rejection passed.");
}
