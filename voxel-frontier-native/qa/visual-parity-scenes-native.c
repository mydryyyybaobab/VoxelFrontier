#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define main vf_scene_unused_app
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
static FILE *edits;
static void stage(int x,int y,int z,int b,const char *name){
 assert(put(x,y,z,b));
 fprintf(edits,"%d %d %d %s\n",x,y,z,name);
}
static void capture(const char *dir,const char *name){
 char path[3072];snprintf(path,sizeof(path),"%s/native-%s.bmp",dir,name);
 int sw,sh,lw,lh;assert(SDL_GetRendererOutputSize(ren,&sw,&sh)==0);
 SDL_RenderGetLogicalSize(ren,&lw,&lh);
 if(lw&&lh)assert(SDL_RenderSetLogicalSize(ren,0,0)==0);
 SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,sw,sh,32,SDL_PIXELFORMAT_ARGB8888);
 assert(surface&&SDL_RenderReadPixels(ren,NULL,surface->format->format,surface->pixels,surface->pitch)==0);
 assert(SDL_SaveBMP(surface,path)==0);SDL_FreeSurface(surface);
 if(lw&&lh)assert(SDL_RenderSetLogicalSize(ren,lw,lh)==0);
}
static void render_scene(const char *dir,const char *name,double time,float yaw,float pitch,int weather,int inventory){
 p.time=time;zone=1;vf_state(&state);state.weather=weather;state.actor_count=0;state.target=0;refill();
 world(yaw,pitch);
 if(inventory)set_inventory(1);
 SDL_SetRenderDrawColor(ren,0,0,0,255);assert(SDL_RenderClear(ren)==0);
 draw();capture(dir,name);
 if(inventory)set_inventory(0);
 printf("{\"name\":\"%s\",\"x\":%.17g,\"y\":%.17g,\"z\":%.17g,\"yaw\":%.17g,\"pitch\":%.17g,\"time\":%.17g,\"rain\":%d}\n",
 name,p.x,p.y,p.z,(double)yaw,(double)pitch,time,weather==VF_RAIN);
}
int main(int argc,char **argv){
 assert(argc==4);
 char msg[VF_TEXT];assert(vf_open_parity_seed(argv[1],184763,msg));recipe_count=vf_recipes(recipe,VF_RECIPES);
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
#ifdef VF_VISUAL_TOUCH_FIXTURE
 int wwidth=844,wheight=430;
#else
 int wwidth=WW,wheight=WH;
#endif
 SDL_Window *w=SDL_CreateWindow("Isolated scene comparison",0,0,wwidth,wheight,SDL_WINDOW_HIDDEN);assert(w);
 ren=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(ren);
 assert(SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND)==0);
 screen_tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,SW,SH);assert(screen_tex);
 edits=fopen(argv[3],"w");assert(edits);
#ifdef VF_VISUAL_TOUCH_FIXTURE
 assert(SDL_RenderSetLogicalSize(ren,WW,WH)==0);
 render_scene(argv[2],"touch-layout-844x430",150,.65f,-.12f,VF_CLEAR,0);
 assert(loot_item("spruce_log",3));
 render_scene(argv[2],"touch-inventory-844x430",150,.65f,-.12f,VF_CLEAR,1);
 set_inventory(1);assert(recipe_book);
 int wx,wy;float lx,ly;
 SDL_RenderLogicalToWindow(ren,400,102,&wx,&wy);
 SDL_RenderWindowToLogical(ren,wx,wy,&lx,&ly);
 craft_click((int)lx,(int)ly,SDL_BUTTON_LEFT);assert(book_afford);
 int indices[VF_RECIPES],count=book_visible(indices),row=-1;
 for(int k=0;k<count;k++)if(!strcmp(recipe[indices[k]].id,"planks")){row=k;break;}
 assert(row>=0);
 while(book_page!=row/4)book_click(420,268);
 SDL_RenderLogicalToWindow(ren,260,133+33*(row%4),&wx,&wy);
 SDL_RenderWindowToLogical(ren,wx,wy,&lx,&ly);
 craft_click((int)lx,(int)ly,SDL_BUTTON_LEFT);assert(book_count_item("planks",0)==4);
 SDL_RenderLogicalToWindow(ren,600,66,&wx,&wy);
 SDL_RenderWindowToLogical(ren,wx,wy,&lx,&ly);
 craft_click((int)lx,(int)ly,SDL_BUTTON_LEFT);assert(!recipe_book);
 set_inventory(0);
 SDL_FRect view={0};SDL_Rect usable;SDL_RenderGetViewport(ren,&usable);
 float x,y;
 SDL_RenderWindowToLogical(ren,0,0,&x,&y);view.x=x;view.y=y;
 SDL_RenderWindowToLogical(ren,844,430,&x,&y);view.w=x-view.x;view.h=y-view.y;
 assert(view.w>=WW-1&&view.h>=WH-1&&usable.w>0&&usable.h>0);
 fclose(edits);SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();assert(vf_close(msg));return 0;
#endif
 Place town=nearest_site(0,0,GEOVILLAGE);assert(town.valid);
 p.x=town.x+5.5;p.z=town.z+8.5;p.y=parity_ground((int)floor(p.x),(int)floor(p.z))+.01;
 render_scene(argv[2],"rainy-village",116,2.70f,-.12f,VF_RAIN,0);
 for(int x=-3;x<=6;x++)for(int z=-1;z<=12;z++){
  stage(x,52,z,8,"cobble");
  if(z>=6&&z<=10){
   if(x>=-2&&x<=3)stage(x,53,z,16,"water");
   else stage(x,53,z,8,"cobble");
  }
  if(z==5||z==11)stage(x,53,z,8,"cobble");
 }
 for(int y=53;y<=55;y++)for(int x=-1;x<=2;x++)stage(x,y,4,28,"glass");
 p.x=.5;p.y=53.01;p.z=1.25;
 render_scene(argv[2],"water-glass",150,.09f,-.16f,VF_CLEAR,0);
 for(int x=30;x<=39;x++)for(int z=2;z<=13;z++){
  stage(x,49,z,65,"mossy_stone");stage(x,54,z,3,"stone");
  if(x==30||x==39||z==2||z==13)
   for(int y=50;y<54;y++)stage(x,y,z,65,"mossy_stone");
 }
 stage(32,50,7,55,"expedition_lantern");stage(37,50,10,45,"torch");
 p.x=33.5;p.y=50.01;p.z=4.5;
 assert(loot_item("iron_pick",1)&&loot_item("spruce_log",18)&&loot_item("bread",3)&&loot_item("expedition_lantern",1));
 slot=3;
 render_scene(argv[2],"lantern-cave",446,.25f,-.08f,VF_CLEAR,0);
 render_scene(argv[2],"inventory",446,.25f,-.08f,VF_CLEAR,1);
 fclose(edits);SDL_DestroyRenderer(ren);SDL_DestroyWindow(w);SDL_Quit();assert(vf_close(msg));return 0;
}
