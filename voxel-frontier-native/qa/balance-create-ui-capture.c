/* Native 1.3 regression ONLY: real SDL menu route + input events + capture.
 * Not included in player binary. All paths refer to disposable test fixtures. */
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static void save_frame(SDL_Renderer *renderer,const char *variable){
 int w=0,h=0;const char *path=getenv(variable);
 if(!path||SDL_GetRendererOutputSize(renderer,&w,&h)<0||w<1||h<1)_Exit(125);
 SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
 if(!surface)_Exit(125);
 if(SDL_RenderReadPixels(renderer,NULL,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)<0||SDL_SaveBMP(surface,path)<0){SDL_FreeSurface(surface);_Exit(125);}
 SDL_FreeSurface(surface);
}
static void push(SDL_Event *e){if(SDL_PushEvent(e)!=1)_Exit(125);}
static void click(int x,int y){SDL_Event event={0};event.type=SDL_MOUSEBUTTONDOWN;event.button.type=SDL_MOUSEBUTTONDOWN;event.button.button=SDL_BUTTON_LEFT;event.button.state=SDL_PRESSED;event.button.clicks=1;event.button.x=x;event.button.y=y;push(&event);}
static void create_world(void){
 const char *seed=getenv("VF_QA_SEED");if(!seed||strlen(seed)>10||strspn(seed,"0123456789")!=strlen(seed))_Exit(125);
 if(*seed){SDL_Event event={0};event.type=SDL_TEXTINPUT;event.text.type=SDL_TEXTINPUT;memcpy(event.text.text,seed,strlen(seed)+1);push(&event);}
 click(300,345);
}
void SDL_RenderPresent(SDL_Renderer *renderer){
 typedef void (*present_fn)(SDL_Renderer *);
 static present_fn real_present;static int frames;
 if(!real_present){void *sym=dlsym(RTLD_NEXT,"SDL_RenderPresent");if(!sym||sizeof(sym)!=sizeof(real_present))_Exit(125);memcpy(&real_present,&sym,sizeof(sym));}
 const char *route=getenv("VF_QA_ROUTE");
 if(!route)_Exit(125);
 int menu_frame;
 if(!strcmp(route,"direct"))menu_frame=0;
 else if(!strcmp(route,"title")){menu_frame=1;if(frames==0)click(300,360);}
 else if(!strcmp(route,"picker")){menu_frame=2;if(frames==0)click(300,240);else if(frames==1)click(300,388);}
 else {_Exit(125);return;}
 if(frames==menu_frame){save_frame(renderer,"VF_QA_MENU_FILE");create_world();}
 else if(frames==menu_frame+1){save_frame(renderer,"VF_QA_WORLD_FILE");SDL_Event quit={0};quit.type=SDL_QUIT;push(&quit);}
 frames++;real_present(renderer);
}
