# Exact Survey Station stage
Survey selection, axis rotation, grading, original (migration-preserved) and redesigned voxel models are tested against Go. The coordinate-only building authors are exported as static C block data, preserving explicit air writes and final values at overlaps. The native side does not run Go for this stage. By design it is not wired into solos until the dependent callbacks and persistence are ready.

- `veto_cell`: the saved/migration `stationVeto` map keyed by 112-block cell. `ls_veto_for_site` reproduces the old site protection check for a nearby saved position; the caller enumerates affected cells and persists protection.
- `blocked_world`: frozen square within 12 blocks, any village with both coordinate differences <49, or a camp at radial distance <29. Reuse the same village and camp plans as the earlier overlays.
- `legacy_cell`: saved/migration `legacyStations` map keyed by 112-block cell.
- `ls_station_within` supplies the Survey Station component of the cave protection callback. Gallery threshold is 59 per axis; Woven uses its own per-axis threshold.
- `ls_overlay` runs after the cave/village/camp overlays, before user edits; frozen chunks skip generated overlays entirely. Calls below gen 13 are no-ops. Game interaction/chest contents, location formatting, and import of saved markers are separate layers.

## Regenerate geometry and verify
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-survey-export_test.go" "$src/export_cave_weave_test.go" "$tmp/reference/"
(cd "$tmp/reference" && VF_SURVEY_GEOMETRY="$tmp/geometry.h" VF_SURVEY_FIXTURES="$tmp/fixtures.txt" go test -run '^TestExportSurveyCParity$' -count=1 -v)
cmp "$src/legacy-survey-geometry.h" "$tmp/geometry.h"
cc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/legacy-survey-test.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/fixtures.txt"
```

The fixtures inject actual Go veto, protection and legacy-map results independently from C. They cover 25,992 candidate cells (3,027 accepted), 3,198 overlay chunks (903 changed), 48 original and 96 redesigned sampled sites, four rotations, boundary cells, and inactive generation.
