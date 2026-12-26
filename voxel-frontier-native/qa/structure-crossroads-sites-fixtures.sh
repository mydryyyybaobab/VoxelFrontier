#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-$here/../../coop-tuning/voxel-frontier}
golang=${GO:-go}
scratch=$(mktemp -d "${TMPDIR:-/tmp}/vf-crossroad-sites.XXXXXX")
trap 'rm -rf -- "$scratch"' EXIT HUP INT TERM
cp -R "$src"/. "$scratch"/
cp "$here/structure-crossroads-sites-export_test.go" "$scratch/structure_crossroads_sites_export_test.go"
python3 - "$scratch/village_crossroads.go" <<'PY'
import sys
from pathlib import Path
p=Path(sys.argv[1])
text=p.read_text()
mark='\tlocal := func(x, y, z int, b byte) { x, z = rotated(x, z, p.turn); put(x, y, z, b) }\n\tcrossroadWell(local, v)'
assert text.count(mark)==1
start=text.index(mark)
end=text.index('\tg := villageGrammar(v.Biome)\n\tfor i, sign := range []int{-1, 1} {', start)
# Copy the complete shared/field/house middle pass verbatim into a test oracle.
with p.open('a') as out:
    out.write('\nfunc (w *World) vfCrossroadSites(v Village, p villagePlan, put placeBlock) {\n'+text[start:end]+'}\n')
PY
(
 cd "$scratch"
 VF_SITE_TABLES="$here/structure-crossroads-sites-tables.h" VF_SITE_FIXTURES="$here/structure-crossroads-sites-fixtures.txt" \
 "$golang" test -run '^TestExportStructureCrossroadSite(Tables|Parity)$' -count=1 -v
)
