# Offline import backing: V F I M P O R T v1
This is a **separate** portable binary, not the Go JSON or the existing Native V8 save. It is a QA-only stream API; no path is opened by the implementation. It never writes the original snapshot, and does not implement UI selection or Native runtime restoration. Call `li_export_stream` with exactly one explicitly chosen offline player index; a fresh `LBBridge` is always derived from that same source before export. This ensures unselected players' world-preservation evidence is reflected only in terrain masks, not retained as characters.

## Commit and activation contract
1. Read source bytes at a read-only path and parse using `lg_parse`. The source may be a copy. Keep the source and original Native world untouched. Display sanitized names/position/inventory summary to identify a profile without leaking the Go player-map keys.
2. Stage a **new** Native import backing file in a new world directory, never the existing world or source path. Use exclusive creation for the staged file. The stream API makes a dry validation pass before any write callback. On any write error, discard the staged file. The callback must write the entire requested span or fail.
3. Flush, close, reopen and independently verify with `li_import_stream`. The reader callback must provide the requested bytes or report short read/error; a zero-byte result when checking EOF is allowed. Reject unknown versions, malformed records, extra trailing bytes, unsupported semantic bounds, or invalid selected profiles.
4. Activate only after full supported-gameplay verification. Commit staged paths atomically using a platform's **no replacement** primitive (plain POSIX rename can overwrite, so is insufficient when a destination may already exist). If multiple files are needed, commit a new isolated directory as a unit. No original file is required by a loaded backing archive.

## Version 1 layout
- Eight ASCII magic bytes `VFIMPORT`, u32 version 1, u32 seed, u8 world flags (spruce, old cave, Woven cave, legacy Depths).
- The canonical 64×64 migration board in grid order: u32 flags, u8 protected generation, u8 ramp bits per cell. Then legacy village slice in saved order, deduplicated/filtered terrain edits (ascending compact coordinate key), and deduplicated frozen chunks (ascending coordinate key; each chunk exactly 16,384 bytes).
- The canonical loaded terrain generation is 14. The archive stores the actual derived masks and effective cave/Depths modes; no source-gen migration is rerun on load. Existing native V8 world_gen=2 and ordinary saves do not use this format.
- Binary64 time and one offline player: retained survival/position, 36 inventory slots, Depths return/progress, selected journal and current/orders state. Then counted chests, kilns, crops and drops. Session keys, unselected player records, transient combat settings, and server drop identifiers are not serialized. Stacks store symbolic item names, not future native catalog indices.
- All numerics have explicit little-endian representation: signed coordinates/amounts use i32, counters use u32 or u64, booleans use u8 bit masks, and floats use IEEE binary64. Strings have a u8 length, verified UTF-8 or bounded symbolic ASCII. No pointer, native struct padding, compiler bitfields, or endian-dependent fwrite is used. Limits: 192 MiB per stream/allocated records plus per-section limits from the snapshot bridge. This schema performs structural/semantic validation, not authentication or a corruption checksum.

`li_import_stream` fills a fresh, caller-owned `LIArchive`. `li_build` restores a stable `LBBridge` over its backing; release the bridge before `li_dispose`. `li_reexport_stream` retains restored masks and emits identical bytes for an unchanged validated archive. The world loader still needs per-item/runtime conversions, new offline drop IDs, a separate saved-world selector/backing lifecycle, validation of spawn occupancy against terrain, and integrated playable restart tests. Historical Go generations below 7 are refused by the underlying bridge.

## Reproduce the portable checks
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/legacy-save-game-export_test.go" "$src/legacy-save-bridge-export_test.go" "$tmp/reference/"
mkdir "$tmp/game" "$tmp/terrain"
(cd "$tmp/reference" && VF_GAME_QA="$tmp/game" VF_BRIDGE_QA="$tmp/terrain" go test -run '^TestExport(GameCParity|SnapshotBridgeCParity)$' -count=1 -v)
cc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/legacy-save-import-test.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/game" "$tmp/terrain"
```
Across six real synthetic Go snapshots, the test exercises one-of-many selection without leaked keys or other profiles, preservation of source bytes, read/validation/write faults, deterministically saved bytes after reload, and 1,101 regenerated chunks after portable reload matching Go. Both legacy and Expanse Depths paths are represented.
