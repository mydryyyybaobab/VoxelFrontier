#include "../solo.c"
#include <assert.h>
#include <inttypes.h>
static uint64_t checksum(uint8_t *b){
 uint64_t h=UINT64_C(14695981039346656037);
 for(int i=0;i<VF_CHUNK;i++){h^=b[i];h*=UINT64_C(1099511628211);}
 return h;
}
int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"r");assert(f);
 char line[256],msg[VF_TEXT],path[1800];int seeds=0,chunks=0,active=0;
 while(fgets(line,sizeof(line),f)){
  if(line[0]=='P'){
   if(active){assert(vf_close(msg));assert(vf_open_seed(path,0,msg)&&world_gen==2);assert(vf_close(msg));}
   uint32_t seed;double x,y,z;
   assert(sscanf(line+2,"%"SCNu32" %lf %lf %lf",&seed,&x,&y,&z)==4);
   snprintf(path,sizeof(path),"%s-%"PRIu32,argv[2],seed);
   assert(vf_open_parity_seed(path,seed,msg));
   if(fabs(p.x-x)>1e-6||fabs(p.y-y)>1e-6||fabs(p.z-z)>1e-6){
    fprintf(stderr,"spawn seed %"PRIu32" got %.3f %.3f %.3f want %.3f %.3f %.3f\n",seed,p.x,p.y,p.z,x,y,z);return 1;
   }
   seeds++;active=1;
  }else{
   int cx,cz;uint64_t want;uint8_t buf[VF_CHUNK];
   assert(active&&line[0]=='C'&&sscanf(line+2,"%d %d %"SCNx64,&cx,&cz,&want)==3);
   assert(vf_chunk(cx,cz,buf));
   uint64_t got=checksum(buf);
   if(got!=want){fprintf(stderr,"seed %"PRIu32" chunk %d %d got %016"PRIx64" want %016"PRIx64"\n",p.seed,cx,cz,got,want);return 1;}
   int x=cx*16+3,z=cz*16+6;
   assert(block(x,34,z)==buf[btr_index(3,34,6)]);
   chunks++;
  }
 }
 assert(active&&vf_close(msg));
 assert(vf_open_seed(path,0,msg)&&world_gen==2);
 int x=3,z=6;assert(put(x,45,z,45));
 assert(vf_close(msg)&&vf_open_seed(path,42,msg)&&world_gen==2);
 assert(block(x,45,z)==45);
 uint8_t out[VF_CHUNK];assert(vf_chunk(0,0,out)&&out[btr_index(x,45,z)]==45);
 assert(!put(4096,45,0,45)&&!put(8150,45,0,45));
 // Exercise the new-mode game loop, not just generator calls.
 for(int ix=-2;ix<=2;ix++)for(int iz=-3;iz<=14;iz++){
  assert(put(ix,44,iz,3));
  for(int iy=45;iy<=49;iy++)assert(put(ix,iy,iz,0));
 }
 p.x=p.z=.5;p.y=45.01;p.food=20;p.hp=20;vy=0;grounded=1;next_spawn=1e10;
 parity_motion=(BPhPlayer){.pos={p.x,p.y,p.z},.ground=1};parity_substep=0;
 BPhPlayer direct=parity_motion;
 VFInput walk={.forward=1};
 for(int i=0;i<20;i++){
  bph_step(parity_physics(),&direct,(BPhInput){.forward=1},20,.05);
  vf_tick(&walk,3);
  assert(hypot(hypot(p.x-direct.pos.x,p.y-direct.pos.y),p.z-direct.pos.z)<1e-7);
 }
 assert(p.z>3.5);
 // Mining in parity mode creates a physical item, not a direct bag grant.
 p.x=.5;p.y=45.01;p.z=.5;vy=0;grounded=1;memset(p.bag,0,sizeof(p.bag));
 assert(put(0,46,2,4));hit.x=0;hit.y=46;hit.z=2;hit.b=4;last.attack=1;last.slot=0;
 int before=drop_count;strike(1.7);
 assert(block(0,46,2)==0&&drop_count==before+1&&p.bag[0].count==0);
 assert(!strcmp(drops[before].item.id,"log")&&drops[before].item.count==1);
 // A naturally generated chest is seeded once, whereas a placed one is empty.
 Place village=nearest_site(0,0,GEOVILLAGE);if(village.valid){
  int found=0;
  for(int cz=btr_div(village.z-25,16);cz<=btr_div(village.z+25,16)&&!found;cz++)
   for(int cx=btr_div(village.x-25,16);cx<=btr_div(village.x+25,16)&&!found;cx++){
    if(!vf_chunk(cx,cz,out))continue;
    for(int i=0;i<VF_CHUNK&&!found;i++)if(out[i]==CHEST){
     int bx=cx*16+i%16,by=i/256,bz=cz*16+i/16%16;
     if(edit_index[address(bx,by,bz)])continue;
     int index=ensure_container(bx,by,bz,CHEST);assert(index>=0);
     VFStack expected[27];nl_generated_chest(&parity_world,bx,by,bz,expected);
     assert(!memcmp(containers[index].bag,expected,sizeof(expected))&&container_nonempty(containers+index));
     memset(containers[index].bag,0,sizeof(expected));
     assert(ensure_container(bx,by,bz,CHEST)==index&&!container_nonempty(containers+index));
     found=1;
    }
   }
  assert(found);
 }
 assert(put(1,46,1,CHEST));
 int placed=ensure_container(1,46,1,CHEST);assert(placed>=0&&!container_nonempty(containers+placed));
 assert(loot_item("planks",9));int from=0;
 while(from<VF_SLOTS&&strcmp(p.bag[from].id,"planks"))from++;
 assert(from<VF_SLOTS);
 int to=(from+1)%VF_SLOTS,third=(from+2)%VF_SLOTS;
 assert(vf_action(VA_SWAP_HALF,"planks",from,to,msg)&&p.bag[from].count==4&&p.bag[to].count==5);
 assert(vf_action(VA_SWAP_ONE,"planks",to,third,msg)&&p.bag[third].count==1);
 assert(!vf_action(VA_SWAP_HALF,"planks",third,from,msg));
 assert(!vf_action(VA_SWAP_ONE,"log",from,to,msg));
 assert(vf_close(msg));
 // An older native format and realm must remain independent of exact mode.
 snprintf(path,sizeof(path),"%s-old",argv[2]);
 assert(vf_open_seed(path,1234,msg)&&world_gen==1);
 assert(world_coord(8192,0)&&!world_coord(4112,0));
 uint8_t old[VF_CHUNK];assert(vf_chunk(0,0,old));uint64_t d=checksum(old);
 assert(vf_close(msg)&&vf_open_parity_seed(path,9999,msg)&&world_gen==1&&p.seed==1234);
 assert(vf_chunk(0,0,old)&&checksum(old)==d&&world_coord(8192,0));
 assert(vf_close(msg));fclose(f);
 printf("Native gameplay API: %d exact initial spawns, %d matching full chunks, physics loop, physical mining loot, natural and placed chest logic, edits/reload and old native compatibility.\n",seeds,chunks);
}
