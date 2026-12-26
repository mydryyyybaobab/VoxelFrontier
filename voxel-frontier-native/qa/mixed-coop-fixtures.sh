#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
src=${VF_GO_REFERENCE:-"$here/../../coop-tuning/voxel-frontier"}
nf="$here/.."
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT HUP INT TERM
if [ -n "${VF_GO_BINARY:-}" ]; then
  game="$VF_GO_BINARY"
else
  (cd "$src" && "${GO:-go}" build -buildvcs=false -o "$temp/go-game" .)
  game="$temp/go-game"
fi
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$nf/vendor/SDL2-2.30.12/include" \
 "$here/mixed-coop-driver.c" "$nf/net.c" -l:libSDL2-2.0.so.0 -lcurl -lm -o "$temp/native"
"${PYTHON:-python3}" "$here/mixed-coop-replay.py" "$src" "$game" "$temp/native"
