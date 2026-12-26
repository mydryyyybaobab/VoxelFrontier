#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp -a "$here/../../coop-tuning/voxel-frontier/." "$tmp"
cp "$here/new-landmarks-export_test.go" "$tmp"
(cd "$tmp"; VF_LANDMARK_FIXTURE="$tmp/fixtures" "${GO:-go}" test -run '^TestExportNewLandmarkParity$' -count=1)
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all "$here/new-landmarks-test.c" -lm -o "$tmp/check"
"$tmp/check" "$tmp/fixtures"
