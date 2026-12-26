#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-$here/../../coop-tuning/voxel-frontier}
golang=${GO:-go}
scratch=$(mktemp -d "${TMPDIR:-/tmp}/vf-crossroads-ramp-export.XXXXXX")
trap 'rm -rf -- "$scratch"' EXIT HUP INT TERM
cp -R "$src"/. "$scratch"/
cp "$here/structure-crossroads-ramps-export_test.go" "$scratch/structure_crossroads_ramps_export_test.go"
python3 - "$scratch/village_crossroads.go" <<'PY'
import sys
from pathlib import Path
p = Path(sys.argv[1])
text = p.read_text()
anchor = '\tg := villageGrammar(v.Biome)\n\tfor i, sign := range []int{-1, 1} {'
assert text.count(anchor) == 1
start = text.index(anchor)
end = text.index('\n}\n\n// Local, graded site', start)
# Copy the production suffix verbatim into a callable ramp-only test seam.
with p.open('a') as out:
    out.write('\nfunc (w *World) vfCrossroadRamps(v Village, p villagePlan, local placeBlock) {\n'+text[start:end]+'\n}\n')
PY
(
 cd "$scratch"
 VF_RAMP_FIXTURES="$here/structure-crossroads-ramps-fixtures.txt" "$golang" test -run '^TestExportStructureCrossroadRampsParity$' -count=1 -v
)
