# Expanded cave stage parity
`legacy-caves-browser.h` ports the browser/Go expanded site selection, walkable gallery columns, gaps and stepped floors, vines, moss, and ore relocation into a QA-only overlay. It is intentionally not enabled on solo worlds yet.
  
Call the overlay after the base terrain, trees and, when appropriate, the woven pass; Go also runs it in Woven worlds. Go then applies village, camp and survey station blocks and saved edits. Layout 1 and generations below 14 skip these galleries, retaining their original base-noise caves. A frozen chunk bypasses chunk generation entirely. Layout 2 uses the expanded stage only; layout 3 uses both Woven and expanded.
 
For exact matches the callback must evaluate Go's candidate order and protection at the proposed **world block coordinates**: frozen-area radius 38; village proximity within 75 blocks along both axes; station 59; camp 52. The harness supplies exact Go-produced masks so it tests the overlay in isolation without claiming those separate generators or existing save imports are implemented. Enable only as part of checked world generation, with the full protection callback, persistent layout policy, and downstream passes ported. Per-world site caching equivalent to Go is a future integration performance consideration.

## Repeat the differential test
From the directory containing `native-c` and `coop-tuning`:
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-export-caves_test.go" "$src/export_cave_weave_test.go" "$tmp/reference/"
(cd "$tmp/reference" && VF_EXPANDED_FIXTURES="$tmp/fixtures.txt" go test -run '^TestExportExpandedCaveParity$' -count=1 -v)
cc -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/legacy-test-caves.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/fixtures.txt"
```
The three per-chunk digests are from authoritative Go base/trees, then the Woven pass where enabled, then the expanded pass. Using Go protection fixtures isolates callback selection from this test rather than bypassing it. No actual saves or live server are needed.
