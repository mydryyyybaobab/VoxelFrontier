#!/bin/sh
set -eu
qa=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT HUP INT TERM
inc="$qa/../vendor/SDL2-2.30.12/include"
"${CC:-cc}" -O1 -D_POSIX_C_SOURCE=200809L -std=c11 -Wall -Wextra -Werror \
  -fsanitize=undefined -fno-sanitize-recover=all "$qa/journal-runtime-test.c" -lm -o "$temp/solo"
"${CC:-cc}" -O1 -D_POSIX_C_SOURCE=200809L -std=c11 -Wall -Wextra -Werror \
  -fsanitize=undefined -fno-sanitize-recover=all -I"$inc" "$qa/journal-wire-test.c" \
  -l:libSDL2-2.0.so.0 -lcurl -lm -o "$temp/wire"
"$temp/solo" "$temp/world"
"$temp/wire"
