/* QA ONLY: capture one SDL frame of our test process and enqueue normal Quit.
   Never linked into the distribution executable. */
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
void SDL_RenderPresent(SDL_Renderer *renderer) {
    typedef void (*present_fn)(SDL_Renderer *);
    static present_fn real_present;
    static int captured;
    if (!real_present) {
        void *sym=dlsym(RTLD_NEXT,"SDL_RenderPresent");
        if (!sym || sizeof(sym)!=sizeof(real_present)) _Exit(125);
        memcpy(&real_present,&sym,sizeof(sym));
    }
    if (!captured) {
        captured=1;
        int w=0,h=0;
        const char *path=getenv("VF_QA_CAPTURE_FILE");
        if (!path || SDL_GetRendererOutputSize(renderer,&w,&h)<0 || w<1 || h<1) _Exit(125);
        SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
        if (!surface) _Exit(125);
        if (SDL_RenderReadPixels(renderer,NULL,SDL_PIXELFORMAT_ARGB8888,surface->pixels,surface->pitch)<0 || SDL_SaveBMP(surface,path)<0) {
            SDL_FreeSurface(surface); _Exit(125);
        }
        SDL_FreeSurface(surface);
        SDL_Event quit={0}; quit.type=SDL_QUIT;
        if (SDL_PushEvent(&quit)!=1) _Exit(125);
    }
    real_present(renderer);
}
