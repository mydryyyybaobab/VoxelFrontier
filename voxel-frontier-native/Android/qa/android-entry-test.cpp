// Host-only seam test, using real SDL events and mock core entry functions.
// This does not claim an Android VM/device test.
#include <cassert>
#include <cstring>
#include <jni.h>
#include <SDL.h>
#include "vf-core-api.h"
extern "C" int SDL_main(int, char **);
extern "C" jint Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeCoreAbiVersion(JNIEnv *, jclass);
extern "C" jboolean Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeNavigateBack(JNIEnv *, jclass);
static int calls;
extern "C" unsigned vf_core_abi_version() { return 1; }
extern "C" int vf_app_run(int argc, char **argv) {
    assert(argc == 1 && argv && !std::strcmp(argv[0], "VoxelFrontier") && !argv[1]);
    ++calls;
    return 17;
}
int main() {
    assert(Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeCoreAbiVersion(nullptr, nullptr) == 1);
    assert(Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeNavigateBack(nullptr, nullptr) == JNI_FALSE);
    char first[] = "VoxelFrontier";
    char *args[] = {first, nullptr};
    assert(SDL_main(1, args) == 17 && calls == 1);
    assert(SDL_Init(SDL_INIT_EVENTS) == 0);
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    assert(Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeNavigateBack(nullptr, nullptr) == JNI_TRUE);
    SDL_Event event{};
    assert(SDL_PollEvent(&event) == 1 && event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE && event.key.state == SDL_PRESSED);
    assert(SDL_PollEvent(&event) == 1 && event.type == SDL_KEYUP && event.key.keysym.sym == SDLK_ESCAPE && event.key.state == SDL_RELEASED);
    assert(SDL_PollEvent(&event) == 0);
    SDL_Quit();
}
