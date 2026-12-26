#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
/* Compile the actual Android UI branch but host its SDL surface on Linux.
   This checks layout only, not an APK install, Android input or GPU. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <SDL.h>
#define __ANDROID__ 1
#define VF_VISUAL_TOUCH_FIXTURE 1
#include "visual-parity-scenes-native.c"
