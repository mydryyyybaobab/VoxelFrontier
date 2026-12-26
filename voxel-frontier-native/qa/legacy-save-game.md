# Read-only C projection of Go full-game saves
`lg_parse` accepts a caller-owned Go `DiskGame` JSON buffer and fills a fresh `LGGame`; `lg_dispose` releases owned memory. It never opens, writes, replaces or uploads a save. This projection is **not** an importer and is not compiled into the game. The caller must retain the original snapshot if anything will later be migrated.

It extracts the raw terrain subset from `legacy-save-browser.h` and the following state:
- Time and a list of locally selectable player records: UTF-8 display name, position, health, hunger, oxygen, cooldown, PvP/critical/crouch metadata, survival milestones, **all 36 bag slots in order**, counts and durability. Map keys are live Go account/session credentials; the parser validates/skips them without keeping a copy or transferring them. Offline selection must not silently overwrite or merge profiles (including two players with the same display name).
- Depths progress, optional return/checkpoint positions, current landmark and survey history, field orders and their cells.
- Chests (the authoritative serialization spells its bag field `Bag`), kiln items/fuel/output/timers, crop timers, and dropped items.
- `lg_depths_layout` mirrors Go's rule: explicit recognized layout wins; otherwise old-band player/drop positions, Depths progress, chests/kilns/crops, edits or exact frozen chunks pin the original realm. Nil players/drops are omitted like the Go runtime filter.

Limits: 128 MiB input and aggregate allocated record storage, 2,048 player records, 32,768 each for chests/kilns/crops/drops, 4,096 survey/order cells per list. Finite floating-point inputs require the default C numeric locale. Typed fields reject duplicates and malformed/nonstrict values; generated JSON names are case-sensitive, and decoded string values have conservative fixed capacities. Unknown fields, player map identifiers, and transient input/station/combat notifications are intentionally not retained. In particular, the parser does not replay stale controls or trust an account token from this file.

Integration still needs preservation-map parsing, Go generation migration rules, safe valid-position and stored-item/terrain validation, item-ID/durability conversion to native structures, user selection of offline profile, and tests proving world terrain plus gameplay survive an independent restart. Operational semantics such as kiln ticks and chest behavior are separate from extracting saved values.

## Repeat with synthetic snapshots serialized by Go
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-save-game-export_test.go" "$tmp/reference/"
mkdir "$tmp/fixtures"
(cd "$tmp/reference" && VF_GAME_QA="$tmp/fixtures" go test -run '^TestExportGameCParity$' -count=1 -v)
cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$src/legacy-save-game-test.c" -o "$tmp/test"
"$tmp/test" "$tmp/fixtures"
```
