#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
inc=${SDL_INCLUDE:-"$here/vendor/SDL2-2.30.12/include"}
out="${VF_CORE_OUT:-$here/build/core-linux}"
mkdir -p "$out"
extra=
[ "${VF_DEV_EXACT:-0}" != 1 ] || extra=-DVF_DEV_EXACT
for unit in client solo net; do
 "${CC:-cc}" -O3 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIC -DVF_CORE_ENTRY $extra -I"$inc" -I"$here" -c "$here/$unit.c" -o "$out/$unit.o"
done
for unit in vf-core vf-entry; do
 "${CXX:-c++}" -O3 -std=c++20 -Wall -Wextra -Werror -ffp-contract=off -fstack-protector-strong -D_FORTIFY_SOURCE=2 -fPIC -pthread -I"$inc" -I"$here" -c "$here/core/$unit.cpp" -o "$out/$unit.o"
done
"${AR:-ar}" rcs "$out/libvoxel_core.a" "$out/client.o" "$out/solo.o" "$out/net.o" "$out/vf-core.o" "$out/vf-entry.o"
printf '%s\n' "$out/libvoxel_core.a"
