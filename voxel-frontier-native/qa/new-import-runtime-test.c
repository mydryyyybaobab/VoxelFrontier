/* Exercise real V9 open/save/close; this test only writes new temp fixtures. */
#include "../solo.c"
#include <assert.h>
static uint64_t checksum(const char *path){
 FILE *f=fopen(path,"rb");assert(f);unsigned char b[4096];NIStream s=ni_stream(f);
 while(ni_read_file(&s,b,sizeof(b))>0){}
 assert(feof(f)&&!ferror(f));fclose(f);return s.hash;
}
static int exists(const char *p){FILE *f=fopen(p,"rb");if(!f)return 0;fclose(f);return 1;}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 char dest[2100],base[2100],temp[2100],linkname[2100],out[2100],old[2100],missing[2100],msg[VF_TEXT];
 const char *source=argv[1],*dir=argv[2];
 assert(snprintf(dest,sizeof(dest),"%s/import.vfs",dir)>0);
 assert(snprintf(base,sizeof(base),"%s/import.vfs.vfbase",dir)>0);
 assert(snprintf(temp,sizeof(temp),"%s/import.vfs.vfnew",dir)>0);
 assert(snprintf(old,sizeof(old),"%s/fresh.vfs",dir)>0);
 assert(snprintf(missing,sizeof(missing),"%s/failed.vfs",dir)>0);
 uint64_t src=checksum(source);
 VFImportProfile profiles[2];
 assert(vf_list_import_profiles(source,NULL,0,msg)==1&&vf_list_import_profiles(source,profiles,2,msg)==1);
 assert(profiles[0].index==0&&!strcmp(profiles[0].name,"Искра")&&profiles[0].used_slots==2);
 assert(!vf_import_go(source,source,0,msg)&&checksum(source)==src);
 assert(!vf_import_go(source,missing,1,msg)&&!exists(missing));
 assert(!vf_open_existing(missing,msg)&&!exists(missing));
 assert(snprintf(out,sizeof(out),"%s/malformed-go.json",dir)>0);
 FILE *malformed=fopen(out,"wb");assert(malformed&&fputs("{\"world\":",malformed)>=0&&!fclose(malformed));
 uint64_t invalid=checksum(out);
 assert(vf_list_import_profiles(out,NULL,0,msg)<0&&!vf_import_go(out,missing,0,msg)&&!exists(missing)&&checksum(out)==invalid);
 assert(vf_open(missing,msg)&&vf_close(msg)); /* ordinary new Native path */
#ifndef _WIN32
 assert(snprintf(linkname,sizeof(linkname),"%s/blocked.vfs",dir)>0);
 assert(symlink(source,linkname)==0);
 assert(!vf_import_go(source,linkname,0,msg)&&!vf_open(linkname,msg)&&checksum(source)==src);
 assert(vf_list_import_profiles(linkname,NULL,0,msg)<0);
 assert(snprintf(out,sizeof(out),"%s/not-a-file",dir)>0&&mkfifo(out,0600)==0);
 assert(vf_list_import_profiles(out,NULL,0,msg)<0);
 assert(!vf_open_existing(out,msg));
 assert(remove(out)==0);
 assert(snprintf(linkname,sizeof(linkname),"%s/linked",dir)>0&&symlink(dir,linkname)==0);
 assert(snprintf(out,sizeof(out),"%s/linked/should-not-create.vfs",dir)>0);
 assert(!vf_import_go(source,out,0,msg)&&!exists(out));
 assert(snprintf(out,sizeof(out),"%s/linked/should-not-create.vfs.vfbase",dir)>0&&!exists(out));
 assert(snprintf(linkname,sizeof(linkname),"%s/block-base.vfs.vfbase",dir)>0&&symlink(source,linkname)==0);
 assert(snprintf(out,sizeof(out),"%s/block-base.vfs",dir)>0);
 assert(!vf_import_go(source,out,0,msg)&&!exists(out)&&checksum(source)==src);
 assert(snprintf(linkname,sizeof(linkname),"%s/block-temp.vfs.vfbase.new",dir)>0&&symlink(source,linkname)==0);
 assert(snprintf(out,sizeof(out),"%s/block-temp.vfs",dir)>0);
 assert(!vf_import_go(source,out,0,msg)&&!exists(out)&&checksum(source)==src);
#endif
 assert(vf_import_go(source,dest,0,msg)&&!on);
 uint64_t fixed=checksum(base),first=checksum(dest);
 assert(!vf_import_go(source,dest,0,msg)&&checksum(dest)==first&&checksum(base)==fixed);
 assert(vf_open(dest,msg)&&on&&ni_stage&&parity_depth_world().legacy);
 VFState st;
 vf_state(&st);
 assert(st.seed==42&&st.hp==16.5&&st.food==13.25&&st.deaths==5&&
        (st.survival_flags&13u)==13u&&(st.depth_progress&35u)==35u);
 assert(container_count==2&&drop_count==1&&ncrops==1&&field_solo.ncells==1);
 assert(block(104,49,100)==CHEST&&put(110,49,100,45));
 p.hp=15.625;p.deaths=6;containers[0].bag[26].count=30;
 FILE *occupied=fopen(temp,"wb");assert(occupied&&fputs("keep",occupied)>=0&&!fclose(occupied));
 uint64_t occupied_sum=checksum(temp);
 assert(!vf_close(msg)&&on&&checksum(dest)==first&&checksum(temp)==occupied_sum);
 assert(remove(temp)==0&&vf_close(msg)&&!on&&checksum(base)==fixed);
 assert(vf_open(dest,msg)&&block(110,49,100)==45&&p.hp==15.625&&p.deaths==6&&containers[0].bag[26].count==30);
 /* Put the player on a half slab under a full ceiling: exactly 1.5
  * blocks clear (Y 49.5 to 51). Native crouch may fit; standing cannot. */
 assert(put(100,49,100,80)&&put(100,51,100,STONE));
 p.x=100.5;p.y=49.5;p.z=100.5;p.eye=1.27;
 parity_motion=(BPhPlayer){.pos={p.x,p.y,p.z},.crouch=1,.ground=1};grounded=1;vy=0;
 BPhVec feet={p.x,p.y,p.z};
 assert(bph_box(parity_physics(),feet,.29,1.8)&&!bph_box(parity_physics(),feet,.29,1.5));
 assert(vf_close(msg)&&checksum(source)==src&&checksum(base)==fixed);
 assert(vf_open_existing(dest,msg)&&p.x==100.5&&p.y==49.5&&p.z==100.5&&p.eye==1.27&&parity_motion.crouch);
 assert(containers[0].bag[26].count==30&&p.bag[0].durability==29&&p.hp==15.625);
 VFInput released={.active=1};vf_tick(&released,3);
 assert(parity_motion.crouch&&p.eye==1.27&&p.x==100.5&&p.y==49.5&&p.z==100.5);
 uint64_t known_delta=checksum(dest);
 assert(put(100,50,100,STONE)&&bph_box(parity_physics(),feet,.29,1.5));
 assert(!vf_close(msg)&&on&&checksum(dest)==known_delta);
 assert(put(100,50,100,AIR)&&put(100,51,100,AIR));vf_tick(&released,3);
 assert(!parity_motion.crouch&&p.eye==1.62&&p.x==100.5&&p.y==49.5&&p.z==100.5);
 assert(vf_close(msg)&&checksum(source)==src&&checksum(base)==fixed);
 assert(vf_open_existing(dest,msg)&&!parity_motion.crouch&&p.eye==1.62&&p.y==49.5&&vf_close(msg));
 assert(vf_open_parity_seed(old,1234,msg));p.deaths=9;p.survival_flags=31;
#ifndef _WIN32
 assert(snprintf(linkname,sizeof(linkname),"%s/fresh.vfs.vfnew",dir)>0);
 assert(symlink(source,linkname)==0);
 assert(!vf_close(msg)&&on&&!exists(old)&&checksum(source)==src);
 assert(unlink(linkname)==0);
#endif
 assert(vf_close(msg)&&vf_open(old,msg)&&p.seed==1234&&!ni_stage&&p.deaths==9&&p.survival_flags==31&&!parity_depth_world().legacy);
 assert(vf_close(msg));
 /* A different or damaged immutable base must never fall through to new-world creation. */
 uint64_t delta=checksum(dest);FILE *bad=fopen(base,"ab");assert(bad&&fputc(0x21,bad)!=EOF&&!fclose(bad));
 assert(!vf_open(dest,msg)&&!on&&checksum(dest)==delta&&checksum(source)==src);
 puts("V9 import/reopen: source unchanged, immutable base bound by digest, no overwrite, no symlink traversal, crouch clearance/retry, V8 lifecycle compatible.");
}
