/* Host simulation of the exact Android private-directory guard and real UI.
 * Never uses a real player's worlds. No Android device/GPU is implied. */
#define VF_ANDROID_PRIVATE_DIR_TEST 1
#define main vf_android_fixture_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);
 char actual[2048],alias[2048],files[2048],blocked[2048],m[VF_TEXT]={0};
 assert(snprintf(actual,sizeof(actual),"%s/app",argv[1])>0);
 assert(snprintf(alias,sizeof(alias),"%s/os-alias",argv[1])>0);
 assert(mkdir(actual,0700)==0&&symlink(actual,alias)==0);
 assert(snprintf(files,sizeof(files),"%s/os-alias/files",argv[1])>0);
 assert(mkdir(files,0700)==0);
 assert(snprintf(save_name,sizeof(save_name),"%s/frontier-c.txt",files)>0);
 VFWorldEntry rows[8];assert(vf_list_worlds(save_name,rows,8,m)<0);
 assert(!vf_set_private_dir(alias)); /* final symlink must be refused */
 assert(vf_set_private_dir(files)); /* an OS-owned ancestor alias is allowed only here */
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)==0);
 SDL_Window *w=SDL_CreateWindow("Android guard fixture",0,0,1400,600,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 assert(SDL_RenderSetLogicalSize(ren,WW,WH)==0);
 assert(SDL_SetRenderDrawColor(ren,255,0,255,255)==0&&SDL_RenderClear(ren)==0);
 clear_backbuffer();
 SDL_Rect edge={0,0,1,1};uint32_t pix=0;
 assert(SDL_RenderReadPixels(ren,&edge,SDL_PIXELFORMAT_ARGB8888,&pix,4)==0);
 assert((pix&0x00ffffff)==0);
 world_menu();assert(zone==6&&world_count==0);
 new_world_menu();menu_text("6042");menu_click(240,340);
 assert(zone==1&&p.seed==6042&&parity_world.villages.gen==BTR_BALANCED_GEN);
 char original[2048];strcpy(original,save_path);assert(loot_item("log",5));assert(vf_close(m));
 world_menu();assert(world_count==1);
 new_world_menu();menu_text("6042");menu_click(240,340);
 assert(zone==1&&strcmp(original,save_path)&&!p.bag[0].count);assert(vf_close(m));
 world_menu();assert(world_count==2);world_menu();assert(world_count==2);
 assert(vf_open_existing(original,m)&&p.bag[0].count==5);assert(vf_close(m));
 assert(snprintf(blocked,sizeof(blocked),"%s/os-alias/files/frontier-c.txt.99",argv[1])>0);
 assert(symlink(original,blocked)==0);
 assert(!vf_open_existing(blocked,m));
 assert(vf_list_worlds(save_name,rows,8,m)==2);
 assert(snprintf(blocked,sizeof(blocked),"%s/../app/frontier-c.txt",files)>0);
 assert(vf_list_worlds(blocked,rows,8,m)<0);
 assert(snprintf(blocked,sizeof(blocked),"%s/outside.txt",argv[1])>0);
 assert(!vf_pref_write(blocked,"VFSET1 1\n",9));
 assert(snprintf(settings_path,sizeof(settings_path),"%s/settings-v1.txt",files)>0);
 assert(settings_commit());user_settings[0]=55;assert(settings_read(settings_path)&&user_settings[0]==75);
 SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 puts("Android private root: original guard rejects alias; trusted root opens; two same-seed worlds saved/reopened; repeated listing, symlink and outside refusal; preference save/read; cleared letterbox pixel.");
 return 0;
}
