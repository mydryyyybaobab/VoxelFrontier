# Import and coexistence recheck
All input below is generated from test fixtures. No real save, user setting, or live Go server is used.

- **Legacy runtime:** `new-import-version-matrix-test.c` reads synthetic versions V1 through V8, fingerprints each file before and immediately after opening (unchanged), explicitly saves and reopens each, and verifies chest contents where the format has chests plus player/tool and block edits. A separate same-seed new V8 world starts without legacy items/edits and leaves the old file unchanged.
- **Go runtime:** `new-import-generation-export_test.go` serializes eight actual Go `DiskGame` fixtures (every generation 7–14), then asks current production `loadGame` for reference terrain. `new-import-generation-test.c` runs the real C import, save, and reopen twice per world. 112 sampled valid full chunks and separate invalid-boundary cases agree, including frozen chunks, edits, and both Depths layouts. Both Go source and immutable Native base keep their fingerprints.
- **Fail closed:** the matrix rejects generations 6 and 15, a Go chest with a populated Native-unrepresentable tail slot, unknown item, obstructed player, and ambiguous duplicate profile; no stage or destination file remains. `new-import-runtime-test.c` separately exercises malformed Go JSON, symlink leaves/ancestors/base/staging, non-regular source paths, occupied destinations, failure to save without closing active state, then retry, and a damaged matching base. Preserved files are checked.
- **UI preferences and world picker:** existing `preferences-guard-test.c` and `world-picker-test.c` cover no-replace first publish, existing recognized preference updates, temp-name collision, unrelated target non-overwrite, refused symlink, and independent same-seed worlds. Existing `test-settings.c` covers rejecting malformed/trailing/out-of-range preferences at the client schema. Guarded `vf_pref_read`/write itself is only the small bounded IO layer, not the whole settings parser.

Remaining representation limits: Go standalone `DiskWorld` without the game/profile envelope is not a selectable runtime import; pre-Gen7 needs its pre-upgrade region-freezing migration; unknown metadata/catalog labels fail rather than approximate. Native uses 27 usable slots per chest (a Go populated tail is refused), 256 total chest+kiln entries, 384 crops, 512 drops, 32 journal marks, and a 32,768-edit mutable delta. Terrain backing limits are separate and greater. Invalid/missing container/crop blocks, malformed snapshots, out-of-range positions or progress and unrepresentable durations/item states are refused. Ephemeral Go account IDs/controls are intentionally not transferred. The Windows/Android filesystem/runtime are not exercised by these Linux runs.

Reproduce using the current local `web-reference` and a Go 1.22+ compiler. Set the supported source path explicitly, rather than using an old release ZIP:
```sh
src="$PWD/native-c"
tmp=$(mktemp -d)
mkdir "$tmp/go-out" "$tmp/native-out" "$tmp/versions"
cp -a web-reference "$tmp/ref"
cp "$src/qa/new-import-generation-export_test.go" "$tmp/ref/"
(cd "$tmp/ref" && VF_GENERATION_FIXTURES="$tmp/go-out" go test -run '^TestExportV9GenerationMatrix$' -count=1 -v)
flags='-std=c11 -Wall -Wextra -Werror -O1 -D_POSIX_C_SOURCE=200809L -ffp-contract=off -fsanitize=address,undefined'
cc $flags "$src/qa/new-import-generation-test.c" -lm -o "$tmp/gen"
cc $flags "$src/qa/new-import-version-matrix-test.c" -lm -o "$tmp/version"
"$tmp/gen" "$tmp/go-out" "$tmp/native-out"
"$tmp/version" "$tmp/versions"
```
