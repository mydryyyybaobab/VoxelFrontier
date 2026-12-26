#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
inc=${SDL_INCLUDE:-"$here/vendor/SDL2-2.30.12/include"}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
core_flags=""
core_link=""
if [ "${VF_TEST_CPP_CORE:-1}" = 1 ]; then
 "${CXX:-c++}" -O1 -g -std=c++20 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all -I"$inc" -pthread -c "$here/core/vf-core.cpp" -o "$tmp/core.o"
 core_flags=-DVF_CPP_CORE
 core_link="$tmp/core.o -lstdc++ -pthread"
fi
for suite in native survival homestead terrain depths field water graphics villagers move field-solo iso afk; do
  "${CC:-cc}" $core_flags -D_POSIX_C_SOURCE=200809L -O1 -g -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all -I"$inc" \
    "$here/test-$suite.c" "$here/net.c" $core_link ${SDL_LIBS:--l:libSDL2-2.0.so.0} -lcurl -lm -o "$tmp/test-$suite"
  SDL_VIDEODRIVER=dummy "$tmp/test-$suite" "$tmp/world-$suite.txt"
done
for mode in desktop touch; do
  extra=
  [ "$mode" != touch ] || extra=-DVF_SETTINGS_TOUCH_TEST
  "${CC:-cc}" $extra $core_flags -D_POSIX_C_SOURCE=200809L -O1 -g -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all -I"$inc" \
    "$here/test-settings.c" "$here/net.c" $core_link ${SDL_LIBS:--l:libSDL2-2.0.so.0} -lcurl -lm -o "$tmp/test-settings-$mode"
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$tmp/test-settings-$mode" "$tmp/world-settings-$mode.txt" "$tmp/prefs-$mode.txt"
done
