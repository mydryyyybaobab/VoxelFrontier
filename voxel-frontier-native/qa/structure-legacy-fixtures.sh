#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
src=${1:-$here/../../coop-tuning/voxel-frontier}
golang=${GO:-go}
scratch=$(mktemp -d "${TMPDIR:-/tmp}/vf-legacy-villages.XXXXXX")
trap 'rm -rf -- "$scratch"' EXIT HUP INT TERM
cp -R "$src"/. "$scratch"/
cp "$here/structure-legacy-export_test.go" "$scratch/structure_legacy_export_test.go"
python3 - "$scratch" <<'PY'
from pathlib import Path
import sys
src=Path(sys.argv[1])
legacy6=(src/"architecture.go").read_text()
legacy7=(src/"frontier_structures.go").read_text()

def between(s,start,end):
    assert s.count(start)==1, start
    a=s.index(start)
    assert end in s[a:], end
    return s[a:s.index(end,a)]

legacy6palette=between(legacy6,"  timber,wall,roof:=","  put:=func(")
legacy6fill=between(legacy6,"  fill:=func(","  // Blend the foundations")
legacy6paint=between(legacy6,"  // Main streets","\n }\n}\n\nfunc villageDestinations")
legacy7intro=between(legacy7,"  // Keep the full generation 7 layout","  w.gradeSettlement(c,cx,cz,v,zones)")
legacy7paint=between(legacy7,"  for _,a:=range roads{fill(","\n }\n}\nfunc frontierDestinations")

# Preserve the production decoration passes verbatim, just remove grading, the
# world/chunk iterator, and clipping; C applies actual procedural grade/clipping.
(src/"structure_legacy_brush_oracle_test.go").write_text(
    "package main\nfunc vfLegacy6Paint(v Village,put placeBlock){\n"
    +legacy6palette+legacy6fill+legacy6paint+"\n}\n"
    +"func vfLegacy7Paint(v Village,put placeBlock){\n"
    +legacy7intro+legacy7paint+"\n}\n"
)
PY
(
 cd "$scratch"
 VF_LEGACY_VILLAGE_TABLES="$here/structure-legacy-tables.h" VF_LEGACY_VILLAGE_FIXTURES="$here/structure-legacy-fixtures.txt" \
 "$golang" test -run '^TestExportStructureLegacyVillage(Tables|Parity)$' -count=1 -v
)
