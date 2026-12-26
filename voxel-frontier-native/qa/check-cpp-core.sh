#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
inc="$here/vendor/SDL2-2.30.12/include"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
san='-fsanitize=undefined -fno-sanitize-recover=all'
"${CXX:-c++}" -std=c++20 -O1 -g -Wall -Wextra -Werror $san -I"$inc" -pthread -c "$here/core/vf-core.cpp" -o "$tmp/core.o"
"${CXX:-c++}" -std=c++20 -O1 -g -Wall -Wextra -Werror $san -I"$inc" -pthread "$here/qa/core-engine-test.cpp" "$tmp/core.o" -l:libSDL2-2.0.so.0 -o "$tmp/core-test"
"$tmp/core-test"
"${CC:-cc}" -D_POSIX_C_SOURCE=200809L -DVF_CPP_CORE -std=c11 -O1 -g -Wall -Wextra -Werror -ffp-contract=off $san -I"$inc" "$here/qa/cinema-render-test.c" "$here/net.c" "$tmp/core.o" -lstdc++ -pthread -l:libSDL2-2.0.so.0 -lcurl -lm -o "$tmp/cinema-test"
SDL_VIDEODRIVER=dummy "$tmp/cinema-test" "$tmp/new-world" "$tmp/balanced.bmp" "$tmp/ultra.bmp" "$tmp/water-2.bmp" "$tmp/water-3.bmp"
