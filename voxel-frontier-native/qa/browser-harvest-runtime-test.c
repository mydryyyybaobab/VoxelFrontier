/* Native entry-point smoke. Requires harvest-browser.inc to be integrated.
 * The required CLI argument is a new disposable test save. */
#include "../solo.c"
#include <assert.h>
static BTPos logs[10],leaves[256];
static int nlog,nleaf;
static void remember_tree(void *unused,BTPos q,int b){
 (void)unused;
 if(block(q.x,q.y,q.z)!=b)return;
 if(btr_is_trunk(b)){assert(nlog<10);logs[nlog++]=q;}
 if(btr_is_foliage(b)){assert(nleaf<256);leaves[nleaf++]=q;}
}
static int world_edit(BTPos p,int b){return put(p.x,p.y,p.z,b);}
static int live(BTPos p){return btr_is_foliage(block(p.x,p.y,p.z));}
int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],42,msg)&&world_gen==2);
 const int x=-224,z=-23;
 bh_tree_shape(harvest_world(),x,z,remember_tree,NULL);
 assert(nlog>=7&&nleaf>50);
 int initial=0;for(int i=0;i<nleaf;i++){initial+=live(leaves[i]);}
 BTPos retain=leaves[0];
 assert(world_edit(retain,block(retain.x,retain.y,retain.z)));
 for(int i=1;i<nlog;i++)assert(world_edit(logs[i],AIR));
 int before=0;for(int i=0;i<nleaf;i++)before+=live(leaves[i]);
 assert(before==initial);
 assert(world_edit(logs[0],AIR));
 int after=0;for(int i=0;i<nleaf;i++)after+=live(leaves[i]);
 assert(after>0&&after<before&&live(retain)); /* neighbor's overlap persists */
 assert(!bh_living_trunk(harvest_world(),x,z));
 parity_world.spruce_species=0;
 assert(harvest_legacy_spruce(logs[0].x,logs[0].y,logs[0].z));
 parity_world.spruce_species=1;

 int drops_before=drop_count;
 assert(put(0,50,0,2)&&put(0,51,0,35));
 crops[ncrops++]=(Crop){0,51,0,35,p.time+90};
 assert(put(0,50,0,STONE)&&!block(0,51,0)&&ncrops==0);
 assert(drop_count==drops_before+1&&!strcmp(drops[drops_before].item.id,"wheat_seeds"));
 assert(drops[drops_before].x==.5&&drops[drops_before].y==51&&drops[drops_before].vy==0);
 assert(put(1,50,0,STONE)&&put(1,51,0,DOOR_X)&&put(1,52,0,DOOR_X+4));
 assert(put(1,50,0,shape_code(0,0))&&!block(1,51,0)&&!block(1,52,0));
 assert(!strcmp(drops[drop_count-1].item.id,"door"));
 assert(put(2,50,0,STONE)&&put(2,51,0,45)&&put(2,50,0,shape_code(0,1))&&block(2,51,0)==45);
 assert(put(3,50,0,STONE)&&put(3,51,0,55)&&put(3,50,0,shape_code(0,3))&&!block(3,51,0));
 assert(!strcmp(drops[drop_count-1].item.id,"expedition_lantern")&&drops[drop_count-1].vy==1.75);

 assert(put(4,50,0,2)&&put(4,51,0,35));
 assert(put(5,50,0,2)&&put(5,51,0,36));
 crops[ncrops++]=(Crop){4,51,0,35,p.time-1};
 crops[ncrops++]=(Crop){5,51,0,36,p.time+90};
 next_farm=0;farm_tick();
 assert(ncrops==1&&crops[0].x==5&&block(4,51,0)==30);
 assert(put_raw(5,50,0,STONE)); /* imported block state can bypass side effects */
 next_farm=0;farm_tick();
 assert(ncrops==0&&block(5,51,0)==AIR&&!strcmp(drops[drop_count-1].item.id,"carrot"));

 assert(vf_close(msg)&&vf_open_parity_seed(argv[1],99,msg));
 assert(p.seed==42&&world_gen==2&&live(retain)&&block(4,51,0)==30);
 int loaded=0;for(int i=0;i<nleaf;i++)loaded+=live(leaves[i]);
 assert(after==loaded&&vf_close(msg));
 puts("C runtime harvest: real overlapping cross-chunk canopy, crop support drops/maturation, door pairing, torch/lantern, native save reload.");
}
