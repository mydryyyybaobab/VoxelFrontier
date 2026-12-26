#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
src="$here/../../coop-tuning/voxel-frontier"
nf="$here/.."
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT HUP INT TERM
[ "$#" -eq 1 ] || { echo 'usage: visual-parity-scenes.sh new-output-directory'; exit 2; }
mkdir "$1"
out=$(CDPATH='' cd -- "$1" && pwd)
(cd "$src" && "${GO:-go}" build -buildvcs=false -o "$temp/go-game" .)
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -I"$nf/vendor/SDL2-2.30.12/include" \
 "$here/visual-parity-scenes-native.c" "$nf/net.c" -l:libSDL2-2.0.so.0 -lcurl -lm -o "$temp/native"
"${PYTHON:-python3}" "$here/visual-parity-scenes.py" "$src" "$temp/go-game" "$temp/native" "$out"
