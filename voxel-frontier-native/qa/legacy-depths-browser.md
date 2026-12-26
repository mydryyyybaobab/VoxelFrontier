# Exact Go Depths terrain and landmarks
This QA stage ports the correct legacy Go band (X 4096–4223, Z −64…63) and Expanse band (X 4096–4863, Z −384…383), immutable boundaries, shelf/roof/melt, ores and cross-chunk growth, entry shrine, the old bridge, fortress relocation and rotation, and the four ground-dependent clue structures. Fixed landmarks are exported from Go as an ordered list of cuboid writes (including explicit air). Native generation of a chunk uses C and static data only.
 
- `LDWorld` carries the seed and the **Go** legacy-layout indicator. Native 0.7's existing homemade lower realm around X 8192 is unrelated even to Go's legacy layout; it must be preserved until there is a deliberate save policy.
- `ld_chunk` writes no bytes for unavailable chunks and otherwise creates Go-equivalent bytes before the existing world edits. Apply valid stored edits after the chunk and never overwrite immutable bedrock. Frozen chunks bypass generation entirely.
- `ld_fort`, `ld_at`, and `ld_local` expose the same fortress coordinate model for eventual marker, portal and chest integration. Progression, entities, portal state, loot, exact save loading and engine integration are not covered. This code is intentionally not enabled.
 
## Reproduce verification
From the workspace containing `native-c` and the Go reference:
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-depths-export_test.go" "$tmp/reference/"
python3 "$src/legacy-depths-export-base.py" "$tmp/reference/depths_world.go" "$tmp/reference/depths_base_qa_test.go"
(cd "$tmp/reference" && VF_DEPTHS_GEOMETRY="$tmp/geometry.h" VF_DEPTHS_FIXTURES="$tmp/fixtures.txt" go test -run '^TestExportDepthsParity$' -count=1 -v)
cmp "$src/legacy-depths-geometry.h" "$tmp/geometry.h"
cc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/legacy-depths-test.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/fixtures.txt"
```
The base digest uses the body of the latest unmodified Go generator truncated at the landmark stage in a generated test-only method. The final digest comes directly from `World.generateDepths`. Production Go, live servers and user saves are never modified.
