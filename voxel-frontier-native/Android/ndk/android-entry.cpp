// Android platform bridge. The SDL thread remains the sole owner of game state.
#include <jni.h>
#include <SDL.h>
#include "vf-core-api.h"

extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char **argv) {
    return vf_app_run(argc, argv);
}

extern "C" JNIEXPORT jint JNICALL
Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeCoreAbiVersion(JNIEnv *, jclass) {
    return static_cast<jint>(vf_core_abi_version());
}

extern "C" JNIEXPORT jboolean JNICALL
Java_game_voxelfrontier_nativepreview_FrontierActivity_nativeNavigateBack(JNIEnv *, jclass) {
    // Native simulation is never called by Java's UI thread. An SDL event
    // uses the same in-game menu path as Escape on desktop, with no save race.
    if ((SDL_WasInit(SDL_INIT_EVENTS) & SDL_INIT_EVENTS) == 0) return JNI_FALSE;
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.type = SDL_KEYDOWN;
    event.key.timestamp = SDL_GetTicks();
    event.key.state = SDL_PRESSED;
    event.key.keysym.sym = SDLK_ESCAPE;
    event.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
    if (SDL_PushEvent(&event) != 1) return JNI_FALSE;
    event.type = SDL_KEYUP;
    event.key.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    (void)SDL_PushEvent(&event);
    return JNI_TRUE;
}
