#include "net.c"
#include <assert.h>
static VFField load(const char *s){
 Tok slots[512];Reader r={s,slots,0,0};
 assert(value(&r,0)==0);
 return net_field(&r,field(&r,0,"field"));
}
int main(void){
 const char *base="{\"field\":{\"rev\":3,\"day\":4,\"marks\":1,\"claimed\":false,"
  "\"board\":[{\"id\":\"stone\",\"goal\":6,\"supply\":{\"id\":\"torch\",\"n\":2}},"
  "{\"id\":\"scout\",\"goal\":4},{\"id\":\"garden\",\"goal\":3}],"
  "\"active\":{\"id\":\"torches\",\"goal\":3,\"count\":2,\"supply\":{\"id\":\"bandage\",\"n\":1}}}}";
 VFField f=load(base);
 assert(f.available&&f.day==4&&f.rev==3&&f.marks==1&&!f.claimed);
 assert(f.board[0].id==VF_F_STONE&&f.board[0].supply==VF_FS_TORCH&&f.board[0].supply_count==2);
 assert(f.active.id==VF_F_TORCHES&&f.active.goal==3&&f.active.count==2&&f.active.supply==VF_FS_BANDAGE);
 assert(!load("{}").available);
 assert(!load("{\"field\":{\"rev\":1,\"day\":1,\"marks\":1,\"claimed\":false,\"board\":[{\"id\":\"stone\",\"goal\":6},{\"id\":\"stone\",\"goal\":6},{\"id\":\"scout\",\"goal\":4}]}}").available);
 assert(!load("{\"field\":{\"rev\":1,\"day\":1,\"marks\":1,\"claimed\":false,\"board\":[{\"id\":\"stone\",\"goal\":6},{\"id\":\"scout\",\"goal\":4},{\"id\":\"garden\",\"goal\":3}],\"active\":{\"id\":\"garden\",\"goal\":3,\"count\":4}}}").available);
 VFField n=f;n.rev--;
 assert(!field_newer(&n,&f));n=f;n.day--;assert(!field_newer(&n,&f));n=f;n.rev++;assert(field_newer(&n,&f));
 puts("Field wire: exact Go config, bounded parsing and stale revision protection passed");
}
