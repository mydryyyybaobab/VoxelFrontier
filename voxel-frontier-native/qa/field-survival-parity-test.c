#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static int quantity(const char *id){
 int n=0;for(int i=0;i<VF_SLOTS;i++)if(!strcmp(p.bag[i].id,id))n+=p.bag[i].count;return n;
}
static int number(const char *id){for(int i=1;i<=VF_F_GARDEN;i++)if(!strcmp(id,vf_field_id(i)))return i;return 0;}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 FILE *f=fopen(argv[1],"rb");assert(f);
 char op,tag[32]="",file[512],msg[VF_TEXT];
 int ok=1,step=0,errors=0,comparisons=0;
 unsigned cases=0;
 while(fscanf(f," %c",&op)==1){
  if(op=='S'){
   if(on)assert(vf_close(msg));
   uint32_t seed;double time;
   assert(fscanf(f,"%31s %" SCNu32 " %lf",tag,&seed,&time)==3);
   int n=snprintf(file,sizeof(file),"%s/%s.vfs",argv[2],tag);assert(n>0&&(size_t)n<sizeof(file));
   assert(vf_open_parity_seed(file,seed,msg));p.time=time;ok=1;step=0;cases++;
  }else if(op=='E'){
   uint64_t rev;int a[13]={0};
   assert(fscanf(f,"%d %d %" SCNu64 " %d %d %d %d %d %d %d %d %d %d %d",
    &a[0],&a[1],&rev,&a[2],&a[3],&a[4],&a[5],&a[6],&a[7],&a[8],&a[9],&a[10],&a[11],&a[12])==14);
   VFField d=field_solo_view();int b[]={ok,d.day,d.marks,d.claimed,d.active.id,d.active.count,
    d.board[0].id,d.board[1].id,d.board[2].id,quantity("torch"),quantity("bread"),quantity("bandage"),(int)p.survival_flags};
   if(rev!=d.rev||memcmp(a,b,sizeof(a))){
    if(errors<20)fprintf(stderr,"order %s step %d: result %d/%d rev %" PRIu64 "/%" PRIu64
      " active %d/%d count %d/%d claimed %d/%d marks %d/%d milestone %u/%d\n",
      tag,step,ok,a[0],d.rev,rev,d.active.id,a[4],d.active.count,a[5],d.claimed,a[3],d.marks,a[2],p.survival_flags,a[12]);
    errors++;
   }
   comparisons++;
  }else{
   step++;
   ok=1;
   if(op=='A'||op=='K'||op=='C'){
    char id[32];assert(fscanf(f,"%31s",id)==1);
    ok=vf_action(op=='A'?VA_FIELD_ACCEPT:op=='K'?VA_FIELD_CLAIM:VA_FIELD_CANCEL,id,0,0,msg);
   }else if(op=='R'){
    assert(vf_close(msg)&&vf_open_existing(file,msg));
   }else if(op=='D'){assert(fscanf(f,"%lf",&p.time)==1);}
   else if(op=='M'){
    int x,y,z,id,n;assert(fscanf(f,"%d%d%d%d%d",&x,&y,&z,&id,&n)==5);
    assert(block(x,y,z)==id);field_solo_mined(id,x,y,z,n);
   }else if(op=='P'||op=='B'||op=='G'){
    int x,y,z,b;assert(fscanf(f,"%d%d%d%d",&x,&y,&z,&b)==4);
    assert(put_raw(x,y,z,b)); /* fixture stage: actual gameplay coverage separate */
    if(op!='B')field_solo_site(op=='P'?VF_F_TORCHES:VF_F_GARDEN,x,y,z);
   }else if(op=='W'){
    int x,z,ground;double y,dx;
    assert(fscanf(f,"%d%d%lf%lf%d",&x,&z,&y,&dx,&ground)==5);
    V3 saved={p.x,p.y,p.z};int old_ground=grounded;
    p.x=x+.5;p.y=y;p.z=z+.5;grounded=ground;
    field_solo_walk(p.x-dx,p.z);
    p.x=saved.x;p.y=saved.y;p.z=saved.z;grounded=old_ground;
   }else if(op=='F'){
    int x,y,z;assert(fscanf(f,"%d%d%d",&x,&y,&z)==3);
    field_solo_amount(VF_F_ANGLING,x,z);
   }else if(op=='H'){
    char id[32];int j;assert(fscanf(f,"%31s %d",id,&j)==2);
    int code=number(id),x=72+j,y=49,z=72;
    if(code==VF_F_STONE||code==VF_F_TIMBER||code==VF_F_ANGLING)field_solo_amount(code,x,z);
    else{
     if(code==VF_F_TORCHES)assert(put_raw(x,y,z,45));
     if(code==VF_F_SCOUT){x=7+j;y=0;z=7;}
     field_solo_site(code,x,y,z);
    }
   }else assert(0);
  }
 }
 fclose(f);assert(vf_close(msg)&&cases==6&&comparisons>=100);
 printf("Field/Survival differential: %u order kinds, %d comparisons, %d mismatches.\n",cases,comparisons,errors);
 return errors!=0;
}
