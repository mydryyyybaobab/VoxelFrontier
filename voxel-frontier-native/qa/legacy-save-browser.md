# Read-only extraction of Go terrain snapshot metadata
`legacy-save-browser.h` parses a caller-provided JSON buffer (`LVF_RAW_WORLD` for a Go `DiskWorld`, `LVF_GAME_WORLD` for its `DiskGame.world` wrapper). It does not open or write files, expose profiles, change a current save, or call into Go. Metadata includes stored seed/generation, spruce, cave/Depths layout IDs, survey-redesign/ramp flags, raw array order for edits, 16,384 decoded bytes per frozen chunk, and all current saved legacy village, station/veto, Expedition village, road and harbor placement maps. Unknown world members are skipped and signaled by `other_terrain_fields`. They remain in the source buffer/file; never reserialize only this subset over the original.

The parser verifies complete structure, integer ranges, standard Go-produced base64 and UTF-8. Typed field names must be normal unescaped exact Go serializer names. Duplicate typed fields and malformed/truncated input fail without changing the output. The conservative reader rejects malformed frozen records instead of continuing after skipping them (Go's subsequent upgrade skips wrong-sized frozen chunks). Input is capped at 128 MiB, with up to 4,096 frozen chunks, 2,000,000 edits, and a maximum depth of 48 for ignored subtrees.

## Remaining migration layers
- `lvf_legacy_caves` and `lvf_woven_caves` derive boot-time cave behavior from the stored values. The original stored generation is **not** automatically upgraded here.
- `lvf_depths_world_only` uses Go's world-local layout choice from raw edits/frozen coordinates. If the full game had no explicit layout, `loadGame` also uses players, progress, chests, kilns, crops and drops to choose legacy when necessary. Do not infer a definitive expanse import from world-only extraction of such an envelope.
- Game integration must parse the saved landmark preservation/structure metadata and gameplay portions, apply Go's coordinate/valid-block/depth-marker filters and deduplicate edits/frozen chunks in original order, match Go's generation migrations, then independently verify derived terrain and imported player state. Existing native worlds follow their own save schema and must remain untouched.

## Repeat test with synthetic Go-authority JSON
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-save-export_test.go" "$tmp/reference/"
mkdir "$tmp/fixtures"
(cd "$tmp/reference" && VF_SAVE_QA="$tmp/fixtures" go test -run '^TestExportTerrainSaveParser$' -count=1 -v)
cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$src/legacy-save-test.c" -o "$tmp/test"
"$tmp/test" "$tmp/fixtures"
```
