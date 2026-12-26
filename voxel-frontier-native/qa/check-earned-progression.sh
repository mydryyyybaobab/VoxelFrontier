#!/bin/sh
# Real in-game input and authoritative actions from clean natural seeds.
# No grants, teleports, fixtures, direct engine edits or user save paths.
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
compile(){ "${CC:-cc}" -O1 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all "$here/qa/$1.c" "$here/solo.c" -lm -o "$tmp/$1"; }
compile clean-modern-iron; "$tmp/clean-modern-iron" "$tmp/seed"
compile clean-modern-deposits
if [ "${1:-}" = --all ]; then
 "$tmp/clean-modern-deposits" "$tmp/seed.39" --portal
 compile clean-modern-fortress; "$tmp/clean-modern-fortress" "$tmp/seed.39"
 cp "$tmp/seed.39" "$tmp/boss.world"
 compile clean-modern-boss-kit; "$tmp/clean-modern-boss-kit" "$tmp/boss.world"
 compile clean-modern-boss; "$tmp/clean-modern-boss" "$tmp/boss.world"
else
 "$tmp/clean-modern-deposits" "$tmp/seed.39" "$@"
fi
compile clean-modern-fishing; "$tmp/clean-modern-fishing" "$tmp/angler"
compile clean-modern-farm; "$tmp/clean-modern-farm" "$tmp/angler.23"
