#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static uint64_t digest(const char *file){
 FILE *f=fopen(file,"rb");assert(f);NIStream s=ni_stream(f);uint8_t b[1024];
 while(ni_read_file(&s,b,sizeof(b))>0){}
 assert(feof(f)&&!ferror(f)&&!fclose(f));return s.hash;
}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 char src[512],dst[512],base[512],oracle[512],msg[VF_TEXT];
 assert(snprintf(src,sizeof(src),"%s/frozen-edit.json",argv[1])>0);
 assert(snprintf(dst,sizeof(dst),"%s/frozen-edit.vfs",argv[1])>0);
 assert(snprintf(base,sizeof(base),"%s/frozen-edit.vfs.vfbase",argv[1])>0);
 assert(snprintf(oracle,sizeof(oracle),"%s/expected.txt",argv[1])>0);
 uint64_t fingerprint=digest(src);
 assert(vf_import_go(src,dst,0,msg));uint64_t backing=digest(base);
 assert(vf_open_existing(dst,msg)&&ni_stage);
 assert(block(100,50,102)==STONE&&ni_base_edit_recorded(ni_stage,100,50,102));
 assert(!ni_base_edited(ni_stage,100,50,102)); /* preserved effective-overlay/chest semantics */
 assert(!ni_base_edit_recorded(ni_stage,102,50,100));
 assert(vf_action(VA_FIELD_ACCEPT,"stone",0,0,msg));
 FILE *expected=fopen(oracle,"rb");assert(expected);
 int x,y,z,count,n=0;uint64_t rev;
 while(fscanf(expected,"%d %d %d %d %" SCNu64,&x,&y,&z,&count,&rev)==5){
  double dx=x+.5-p.x,dz=z+.5-p.z,dy=y+.5-p.y-p.eye;
  VFInput look={.active=1,.yaw=(float)atan2(dx,dz),.pitch=(float)atan2(dy,hypot(dx,dz))};
  vf_tick(&look,3);
  assert(p.target&&p.tx==x&&p.ty==y&&p.tz==z&&block(x,y,z)==STONE);
  look.attack=1;
  for(int j=0;j<220&&block(x,y,z)!=AIR;j++)vf_tick(&look,1);
  assert(block(x,y,z)==AIR);
  VFField d=field_solo_view();assert(d.active.id==VF_F_STONE&&d.active.count==count&&d.rev==rev);
  n++;
  if(n==2){
   assert(vf_close(msg)&&vf_open_existing(dst,msg));
   assert(block(100,50,102)==AIR&&block(102,50,100)==AIR&&ni_base_edit_recorded(ni_stage,100,50,102));
   d=field_solo_view();assert(d.active.id==VF_F_STONE&&d.active.count==1&&d.rev==rev);
  }
 }
 assert(n==3&&feof(expected)&&!ferror(expected)&&!fclose(expected));
 assert(vf_close(msg)&&digest(src)==fingerprint&&digest(base)==backing);
 puts("Frozen field-order parity: same visible stone, retained historical edit credited 0; untouched stones credited 1 and 2 across V9 reload. Source and base unchanged.");
}
