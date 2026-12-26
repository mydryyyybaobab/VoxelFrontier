#ifndef VF_SOLO
#define VF_SOLO
#include "vf_bridge.h"
#include <stddef.h>
typedef struct {size_t index; char name[97]; double x,y,z,hp,food; int used_slots;} VFImportProfile;
/* Read-only list (returns total, -1 on error) then explicit zero-based import.
 * Import creates dest and dest.vfbase; it never opens or overwrites either. */
int vf_list_import_profiles(const char *source,VFImportProfile *out,size_t capacity,char *msg);
int vf_import_go(const char *source,const char *dest,size_t selected,char *msg);
#if defined(__ANDROID__) || defined(VF_ANDROID_PRIVATE_DIR_TEST)
/* Internal startup hook: only the OS-provided private app directory is trusted. */
int vf_set_private_dir(const char *path);
#endif
int vf_open(const char *path,char *msg);
int vf_open_existing(const char *path,char *msg);
int vf_open_seed(const char *path,uint32_t seed,char *msg);
/* Development gate: new authoritative terrain format. Legacy entry stays intact. */
int vf_open_parity_seed(const char *path,uint32_t seed,char *msg);
/* New world creation always starts empty and atomically publishes a new save.
 * The caller supplies the usual SDL preference save path as a basename. */
typedef struct {char path[2048]; uint32_t seed; int seed_known; uint64_t modified; int balanced;} VFWorldEntry;
int vf_list_worlds(const char *base,VFWorldEntry *entries,size_t capacity,char *msg);
int vf_create_world(const char *base,uint32_t seed,char *created,size_t capacity,char *msg);
/* Explicit Classic creation reserved for parity/regression fixtures, not the Native new-world UI. */
int vf_create_classic_world(const char *base,uint32_t seed,char *created,size_t capacity,char *msg);
/* Small user preference sidecar; same guarded no-follow/atomic IO as saves. */
int vf_pref_read(const char *path,char *data,size_t capacity,size_t *size);
int vf_pref_write(const char *path,const char *data,size_t size);
/* Fixed storage failure stage + number; contains no path or file data. */
void vf_storage_diagnostic(char *out,size_t capacity);
int vf_profile_write(const char *path,const char *data,size_t size);
void vf_tick(const VFInput *in,int steps);
void vf_state(VFState *out);
int vf_chunk(int x,int z,uint8_t *dst);
int vf_action(int kind,const char *id,int from,int to,char *msg);
int vf_command(const char *line,char *msg);
int vf_save(char *msg);
int vf_close(char *msg);
int vf_recipes(VFRecipe *dst,int max_count);
#endif
