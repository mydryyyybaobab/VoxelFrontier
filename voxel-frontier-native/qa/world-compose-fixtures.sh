#!/bin/sh
set -eu
qa=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
src="$qa/../../coop-tuning/voxel-frontier"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT INT HUP TERM
cp -a "$src/." "$temp/"
cp "$qa/world-compose-export_test.go" "$temp/"
python3 - "$temp" <<'PY'
from pathlib import Path
import sys
root = Path(sys.argv[1])
src = (root / "world.go").read_text()
start = src.index("func (w *World) generate(")
end = src.index("// World methods are called", start)
body = src[start:end].replace(") generate(", ") qaGenerateWithoutVillageGeometry(", 1)
line = " if w.Gen>=4{w.buildVillages(c,cx,cz)}\n"
assert body.count(line) == 1
(root / "world_compose_oracle_test.go").write_text("package main\n\n" + body.replace(line, "", 1))
PY
fixture="$temp/fixtures"
(cd "$temp" && VF_COMPOSE_FIXTURES="$fixture" "${GO:-go}" test -run '^TestExportComposedSurface$' -count=1 -v)
"${CC:-cc}" -O2 -ffp-contract=off -Wall -Wextra -Werror -std=c11 -fsanitize=undefined -fno-sanitize-recover=all "$qa/world-compose-test.c" -lm -o "$temp/check"
"$temp/check" "$fixture"
