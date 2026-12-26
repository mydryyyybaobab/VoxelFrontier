/* Shared UI consumption: bind the initial snapshot without replaying an old
 * strike, then accept only monotonic counter increases in this scene. */
typedef struct {
 uint64_t hit_seq,strike_seq;
 double hit_until,strike_until,hit_damage,strike_damage;
 int ready,critical;
} VFCombatFeedback;
static void vf_combat_feed(VFCombatFeedback *f,const VFState *s,double now){
 if(!f->ready){
  f->ready=1;f->hit_seq=s->hit_seq;f->strike_seq=s->strike_seq;return;
 }
 if(s->hit_seq>f->hit_seq){
  f->hit_seq=s->hit_seq;
  if(s->hit_damage>0){f->hit_damage=s->hit_damage;f->hit_until=now+.65;}
 }
 if(s->strike_seq>f->strike_seq){
  f->strike_seq=s->strike_seq;
  if(s->strike_damage>0){f->strike_damage=s->strike_damage;f->strike_until=now+.65;f->critical=s->critical;}
 }
}
