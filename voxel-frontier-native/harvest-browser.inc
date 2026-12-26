/* Include after parity_spawn_mining_drop and after drops/crops state.
 * Keep put_raw as the original low-level mutation. The modern live edit path
 * wraps it; replaying saves and older native modes keep their raw semantics. */
#include "qa/browser-harvest-port.h"

static int harvest_read(void *ctx,BTPos at){(void)ctx;return block(at.x,at.y,at.z);}
static int harvest_edited(void *ctx,BTPos at){
 (void)ctx;return edited_block(at.x,at.y,at.z);
}
static int harvest_raw(void *ctx,BTPos at,int b){
 (void)ctx;return put_raw(at.x,at.y,at.z,b);
}
static void harvest_crop_memo(void *ctx,BTPos at){
 (void)ctx;
 int i=crop_index(at.x,at.y,at.z);
 if(i>=0)crops[i]=crops[--ncrops];
}
static double harvest_rng(void *ctx){(void)ctx;return parity_random();}
static void harvest_drop(void *ctx,BTPos at,const char *id,int n,int mode){
 (void)ctx;
 if(mode==BH_DROP_TOSSED){parity_spawn_mining_drop(at.x,at.y,at.z,id,n);return;}
 VFStack item={.count=n};snprintf(item.id,sizeof item.id,"%s",id);
 add_drop(item,at.x+.5,at.y,at.z+.5,0);
}
static BHWorld harvest_world(void){
 return (BHWorld){parity_world.villages.seed,parity_world.villages.gen,parity_world.spruce_species,
  NULL,harvest_read,harvest_edited,harvest_raw,harvest_crop_memo,harvest_drop,harvest_rng};
}
typedef struct {BTPos at;int id,found;} FieldTrunk;
static void field_trunk_match(void *opaque,BTPos at,int b){
 FieldTrunk *q=opaque;
 if(b==q->id&&btr_eq(at,q->at))q->found=1;
}
static int field_natural_trunk(int b,int x,int y,int z){
 BHWorld w=harvest_world();
 if(!btr_is_trunk(b)||!btr_tree(w.seed,w.gen,x,z))return 0;
 FieldTrunk q={{x,y,z},b,0};
 bh_tree_shape(w,x,z,field_trunk_match,&q);
 return q.found;
}
static inline int harvest_legacy_spruce(int x,int y,int z){
 return bh_old_spruce(harvest_world(),(BTPos){x,y,z});
}
static inline int harvest_remove_unsupported(int x,int y,int z){
 return bh_remove_unsupported(harvest_world(),(BTPos){x,y,z},block(x,y,z));
}
static int put(int x,int y,int z,int b){
 if(world_gen!=2||!on)return put_raw(x,y,z,b);
 if(!can_write_voxel(x,y,z))return 0;
 int low=block(x,y,z);
 if(is_door(low)&&!is_door(b)){
  int base=y-(low>=50),id=block(x,base,z);
  if(id>=46&&id<50&&block(x,base+1,z)==id+4&&!can_write_door_pair(x,base,z))return 0;
 }
 if(!bh_full_top(b)){
  int above=block(x,y+1,z);
  if(above>=46&&above<50){
   unsigned needed=!edit_index[address(x,y,z)]+!edit_index[address(x,y+1,z)];
   if(block(x,y+2,z)==above+4){
    if(!can_write_voxel(x,y+2,z))return 0;
    needed+=!edit_index[address(x,y+2,z)];
   }
   if(!can_write_voxel(x,y+1,z)||edit_count+needed>EDITMAX)return 0;
  }
 }
 return bh_edit(harvest_world(),(BTPos){x,y,z},b);
}
