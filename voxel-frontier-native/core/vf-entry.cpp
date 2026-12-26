#include "../vf-core-api.h"
extern "C" int vf_legacy_app_run(int argc,char **argv);
extern "C" unsigned vf_core_abi_version(void) {return 1u;}
extern "C" int vf_app_run(int argc,char **argv) {
 if(argc<=0 || !argv || !argv[0]) return 2;
 int rc=vf_legacy_app_run(argc,argv);
 vf_core_render_shutdown();
 return rc;
}
