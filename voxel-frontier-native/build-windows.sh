#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
: "${SDL_MINGW_ROOT:?path ending in x86_64-w64-mingw32}"
out="$here/build/win"
mkdir -p "$out"
for unit in client solo net; do
 "${ZIG:-zig}" cc -target x86_64-windows-gnu -O3 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -DVF_CORE_ENTRY -I"$SDL_MINGW_ROOT/include/SDL2" -I"$here" -c "$here/$unit.c" -o "$out/$unit.o"
done
for unit in vf-core vf-entry; do
 "${ZIG:-zig}" c++ -target x86_64-windows-gnu -O3 -std=c++20 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -I"$SDL_MINGW_ROOT/include/SDL2" -I"$here" -c "$here/core/$unit.cpp" -o "$out/$unit.o"
done
"${ZIG:-zig}" c++ -target x86_64-windows-gnu -O3 -s -std=c++20 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -I"$SDL_MINGW_ROOT/include/SDL2" "$here/platform/windows/main.cpp" "$out/client.o" "$out/solo.o" "$out/net.o" "$out/vf-core.o" "$out/vf-entry.o" -o "$out/VoxelFrontier-Native.exe" \
 "$SDL_MINGW_ROOT/lib/libSDL2main.a" "$SDL_MINGW_ROOT/lib/libSDL2.a" \
 -Wl,--subsystem,windows,--dynamicbase,--nxcompat -lwinhttp -lm -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm \
 -limm32 -lole32 -loleaut32 -lshell32 -lsetupapi -lversion -luuid -lcfgmgr32
