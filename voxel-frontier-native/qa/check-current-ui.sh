#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
inc="$here/vendor/SDL2-2.30.12/include"
flags="-D_POSIX_C_SOURCE=200809L -O1 -g -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all"
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
core_link=""
if [ "${VF_TEST_CPP_CORE:-1}" = 1 ]; then
 "${CXX:-c++}" -O1 -g -std=c++20 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all -I"$inc" -pthread -c "$here/core/vf-core.cpp" -o "$tmp/core.o"
 flags="$flags -DVF_CPP_CORE"
 core_link="$tmp/core.o -lstdc++ -pthread -l:libSDL2-2.0.so.0"
fi
compile(){ "${CC:-cc}" $flags -I"$inc" "$@" $core_link -lm -o "$tmp/test"; }
for suite in door-api-regression combat-native-test console-api-test journal-runtime-test field-source-events-test; do
 compile "$here/qa/$suite.c"; "$tmp/test" "$tmp/$suite.world"
done
mkdir "$tmp/worlds" "$tmp/ui-worlds" "$tmp/prefs" "$tmp/direct-profile"
compile "$here/qa/preferences-guard-test.c"; "$tmp/test" "$tmp/prefs"
compile "$here/qa/direct-profile-ui-test.c" "$here/net.c" -l:libSDL2-2.0.so.0 -lcurl; "$tmp/test" "$tmp/direct-profile"
compile "$here/qa/world-picker-test.c"; "$tmp/test" "$tmp/worlds"
compile "$here/qa/clean-modern-survival.c" "$here/solo.c"; "$tmp/test" "$tmp/natural"
for suite in combat-wire-test journal-wire-test scene-wire-test; do
 compile "$here/qa/$suite.c" -l:libSDL2-2.0.so.0 -lcurl; "$tmp/test"
done
for suite in door-render-regression combat-render-test; do
 compile "$here/qa/$suite.c" "$here/solo.c" "$here/net.c" -l:libSDL2-2.0.so.0 -lcurl; "$tmp/test"
done
for suite in scene-props-test recipe-book-test; do
 compile "$here/qa/$suite.c" "$here/net.c" -l:libSDL2-2.0.so.0 -lcurl; "$tmp/test" "$tmp/$suite.world"
done
compile "$here/qa/native-user-flow.c" "$here/net.c" -l:libSDL2-2.0.so.0 -lcurl; "$tmp/test" "$tmp/ui-worlds"
printf '%s\n' 'All current offline gate scenarios passed.'
