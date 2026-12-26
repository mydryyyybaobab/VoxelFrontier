#ifndef VF_NET
#define VF_NET
#include "solo.h"
int vn_start_named(const char *code,const char *endpoint,const char *name,const char *previous,char *err);
int vn_profile(char token[49]);
int vn_start(const char *invite,const char *endpoint,char *err);
enum { VN_RELAY_UNKNOWN,VN_RELAY_CHECKING,VN_RELAY_ONLINE,VN_RELAY_ELECTING,VN_RELAY_OFFLINE,VN_RELAY_UNREACHABLE,VN_RELAY_RESUMING };
int vn_invite_code(const char *text,char out[41]);
#ifndef __ANDROID__
int vn_start_direct(const char *name,const char *previous,char *err);
int vn_check_direct(char *err);
#endif
int vn_check_relay(const char *endpoint,char *err);
int vn_relay_phase(void);
void vn_cancel(void);
void vn_stop(void);
int vn_ready(char *msg);
void vn_state(VFState *s);
typedef struct {
 double vx,vy,vz;uint64_t serial,ack,received_ms,rtt_ms;
 int ground,split,tools,hard,deaths,depths_expanded;
} VNMotion;
void vn_frame(VFState *s,VNMotion *motion);
void vn_input(const VFInput *i);
int vn_chunk(int x,int z,uint8_t *b);
int vn_action(int kind,const char *id,int from,int to,char *msg);
int vn_event(char *msg);
int vn_chat(const char *text,char *msg);
int vn_chat_history(VFChat *out,int limit,int skip);
#endif
