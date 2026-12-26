#!/bin/sh
set -eu
qa=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
ref="$qa/../../coop-tuning/voxel-frontier"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT INT HUP TERM
cp -a "$ref/." "$temp/"
cp "$qa/world-runtime-export_test.go" "$temp/"
(cd "$temp" && VF_RUNTIME_FIXTURES="$temp/oracle" "$GO" test -run '^TestExportNativeRuntimeWorld$' -count=1 -v)
cc -O2 -ffp-contract=off -Wall -Wextra -Werror -std=c11 -fsanitize=undefined -fno-sanitize-recover=all "$qa/world-runtime-test.c" -lm -o "$temp/check"
"$temp/check" "$temp/oracle" "$temp/save"
