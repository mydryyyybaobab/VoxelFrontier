#!/bin/sh
set -eu
qa=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT INT HUP TERM
cp -a "$qa/../../coop-tuning/voxel-frontier/." "$temp/"
cp "$qa/new-fishing-export_test.go" "$temp/"
(cd "$temp" && VF_NATIVE_FISH="$temp/fixture" "$GO" test -run '^TestExportNativeFishing$' -count=1)
cc -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all "$qa/new-fishing-test.c" -lm -o "$temp/test"
"$temp/test" "$temp/fixture" "$temp/save"
