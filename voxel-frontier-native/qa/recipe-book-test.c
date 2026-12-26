#define main vf_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);
 char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 SDL_Window *w=SDL_CreateWindow("Recipe fixture",0,0,WW,WH,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 zone=1;memset(p.bag,0,sizeof(p.bag));assert(loot_item("spruce_log",3));
 vf_state(&state);recipe_count=vf_recipes(recipe,VF_RECIPES);set_inventory(1);assert(recipe_book);
 int ids[VF_RECIPES];int n=book_visible(ids),at=-1;
 for(int i=0;i<n;i++)if(!strcmp(recipe[ids[i]].id,"planks"))at=i;
 assert(at>=0);book_page=at/4;
 craft_click(250,120+(at%4)*33,SDL_BUTTON_RIGHT);
 assert(book_count_item("log",1)==3);
 craft_click(250,120+(at%4)*33,SDL_BUTTON_LEFT);
 assert(book_count_item("log",1)==2&&book_count_item("planks",0)==4);
 book_afford=1;n=book_visible(ids);assert(n>0);
 for(int i=0;i<n;i++)assert(book_can_craft(&recipe[ids[i]]));
 craft_click(600,60,SDL_BUTTON_LEFT);assert(!recipe_book);
 craft_click(600,60,SDL_BUTTON_LEFT);assert(recipe_book);
 craft_click(620,300,SDL_BUTTON_LEFT);assert(transfer_amount==1);
 craft_click(620,300,SDL_BUTTON_LEFT);assert(transfer_amount==2);
 set_inventory(0);assert(vf_close(msg));SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();
 puts("Recipe book: live safe crafting, right-click no craft, affordability filter, grid and stack toggles");
}
