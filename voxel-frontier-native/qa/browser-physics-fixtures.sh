#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
source="$here/../../coop-tuning/voxel-frontier"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT INT TERM
cp -a "$source/." "$temp/"
cp "$here/browser-physics-export_test.go" "$temp/"
(cd "$temp" && VF_PHYSICS_FIXTURES="$temp/fixtures" "${GO:-go}" test -run '^TestExportBrowserPhysics$' -count=1)
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined -fno-sanitize-recover=all "$here/browser-physics-test.c" -lm -o "$temp/check"
"$temp/check" "$temp/fixtures"
