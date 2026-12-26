#ifndef VF_CORE_API_H
#define VF_CORE_API_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Platform ABI. argv is borrowed, mutable, and NULL-terminated. One call at a
 * time; all platform-facing SDL calls occur on this calling thread. */
int vf_app_run(int argc, char **argv);
unsigned vf_core_abi_version(void);
/* Internal renderer ABI: synchronous callback, immutable context; disjoint
 * rows only. These calls are owned by the single game/render thread. */
typedef void (*VFCoreRows)(const void *context, int begin, int end);
int vf_core_render_rows(VFCoreRows rows,const void *context,int width,int height,int thread_override);
void vf_core_render_shutdown(void);
typedef struct {int x,y,z,b;} VFCoreLamp;
int vf_core_scan_cache(const uint8_t *map,size_t map_len,int span,int lo,int hi,int minx,int minz,
                       uint8_t *upper,size_t upper_len,VFCoreLamp *lamps,size_t lamp_cap);
/* Material bloom (ARGB8888; no depth/HUD modifications). */
int vf_core_cinema_bloom(uint32_t *frame,size_t pixels,int width,int height);
#ifdef __cplusplus
}
#endif
#endif
