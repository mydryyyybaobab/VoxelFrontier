#!/bin/sh
# Regenerate fixtures using the actual Go frontend authority with a single
# output-stage cut in a temporary copy. No runtime files are changed.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-$here/../../coop-tuning/voxel-frontier}
golang=${GO:-go}
scratch=$(mktemp -d "${TMPDIR:-/tmp}/vf-crossroads-export.XXXXXX")
trap 'rm -rf -- "$scratch"' EXIT HUP INT TERM
cp -R "$src"/. "$scratch"/
cp "$here/structure-crossroads-export_test.go" "$scratch/structure_crossroads_export_test.go"
python3 - "$scratch/village_crossroads.go" <<'PY'
import sys
from pathlib import Path
p = Path(sys.argv[1])
text = p.read_text()
anchor = '\tlocal := func(x, y, z int, b byte) { x, z = rotated(x, z, p.turn); put(x, y, z, b) }\n\tcrossroadWell(local, v)'
assert text.count(anchor) == 1, 'crossroad staging boundary changed'
# Scope of this symbol is the _test fixture. Normal builds never see this edit.
p.write_text(text.replace(anchor, '\tif vfCrossroadStopAfterRoads { return }\n' + anchor))
PY
(
 cd "$scratch"
 VF_CROSSROAD_FIXTURES="$here/structure-crossroads-fixtures.txt" "$golang" test -run '^TestExportStructureCrossroadsParity$' -count=1 -v
)
