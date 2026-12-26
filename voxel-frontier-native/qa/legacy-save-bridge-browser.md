# Loaded Go snapshot → read-only composed terrain
`lb_build` builds immutable save indices and derived migration masks in a fresh `LBBridge`. Feed its `world` to `bp_chunk`; keep the bridge's address and the parsed save stable for its whole lifetime. Release with `lb_dispose` before freeing the parsed save. Use `lg_parse` and pass the full `LGGame` for Go's player, journal, storage and drop occupancy; pass a plain `LVFWorld` and NULL for a terrain-only Go snapshot. This stage has no file I/O, no game integration, and does not change the parsed source.

Supported stored generations are 7–14, matching the loaded Go generation-14 world. New cave mode still depends on the original stored generation and layout ID. The bridge refuses future unknown terrain fields, unsupported generations, or unsafe persistent legacy-village coordinates rather than silently generating an approximate world. Generations 1–6 still need Go's special full pre-upgrade terrain snapshots in occupied buffers/settlements and must not route here.

The adapter:
- validates supported terrain/block ranges, excludes Go's Depths boundary and fixed furnishings, indexes and deduplicates edits in source order (last valid edit wins), and stores only references to frozen bytes (last valid frozen record wins). Frozen chunks bypass edits and all generation; unsupported chunks do not write output;
- restores saved legacy villages in recorded order, historical generation cell flags, Expedition cells, survey-veto and old-geometry cells, ramp-side vetoes and harbor vetoes;
- derives migration masks from eligible edits plus actual player, journal, chest, kiln, crop and drop evidence. Reuses the current exact C village, station and ramp rules. The old-Depths layout selection comes from the gameplay reader when available.

## Verify against authoritative Go `loadGame`
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-save-bridge-export_test.go" "$tmp/reference/"
mkdir "$tmp/fixtures"
(cd "$tmp/reference" && VF_BRIDGE_QA="$tmp/fixtures" go test -run '^TestExportSnapshotBridgeCParity$' -count=1 -v)
cc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/legacy-save-bridge-test.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/fixtures"
```
Fixtures are synthetic only. Across five saved worlds (Gen14 with persisted marks, Gen14 with ramp and station migration, plus Gen13, Gen12 and Gen7 migrations), 1,705 valid composed chunks match the Go authority, including 19 frozen chunks; 10,125 effective site mask checks match, and all tested invalid coordinates leave output unchanged. This is terrain-only testing, not a claim of restoring playable native profiles.
