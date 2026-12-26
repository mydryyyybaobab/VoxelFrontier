# Field orders and survival source-event gate
Authority: pinned `web-reference/commissions.go` and `web-reference/web/field-board.js`.

`field-survival-parity-export_test.go` drives the actual Go Game action dispatch, emits full public field snapshots, and uses Go's real save/reopen to recheck durable progress. The C `field-survival-parity-test.c` drives the public Native accept/cancel/claim calls and true save/reopen. It compares day, revision, offered IDs, active ID and count, daily cap, marks, first-supply inventory and immediate Survival milestones at each checked transition. Timer setup and event-hook injection are isolated test seams: the script's high trunks and mossy stone are selected from actual generated Go blocks and verified to be the same untouched block in C before exercising the hook; this test does not claim to have physically mined these in survival. For torches, garden, scout and fishing it likewise exercises the relevant hooks, not the renderer. The deliberate second-day submissions use staged repeatable hook inputs, not a second natural playthrough.

The baseline had 34 cascading differences in 150 observations. After the fixes all 150 matched across the six order kinds. Separate included Native `field-source-events-test.c` drives actual public placement/use/movement/time and acquisition paths: three placed torches, early-reel refusal and three caught fish in open deep water, actual movement into four separate new chunk centers, and three plantings. It then confirms the log-pickup, workbench and pick crafting, torch crafting and timed smelting/kiln retrieval event mapping and reload of the five milestones. That fixture provisions test terrain/resource stock explicitly; only the named actions are genuine gameplay input. The three pinned JS tests cover missing optional board, view changes and focus, stale snapshot rejection, cancel confirmation, disabled claims and error/success UI.

## Runtime fixes covered
- Exact modern Native orders use Go's Stone/MossyStone IDs 3/65 and the exact generated trunk footprint and species (not a four-block proxy and not a village-radius veto). Keep the legacy Native fallback.
- The modern scout height gate now matches Go's ground surface filtering, including solid glass and chests, omitting tree logs/foliage and doors; explicit walk input and new chunk center requirements still apply.
- Go Survival learns on successful craft, physical pickup and kiln retrieval, plus reconstruction from the loaded bag. It does not learn immediately from a field first-supply bundle or from a chest transfer, and does not learn on every tick. Console `/give` also does not teach immediately. A reward or granted torch surviving in the bag may still lead to the milestone after reopen; that is Go's existing load behavior and is tested.
- For old imported frozen chunks, the field-only classifier now honors Go's retained historical edit record even when frozen bytes take precedence. The existing effective-overlay classifier still excludes these records for chest/other behavior. `field-frozen-edit-export_test.go` and `field-frozen-edit-test.c` exercise actual Go aiming/mining and public Native aim/ticks on a loaded synthetic V9 import. The historical record and visible bytes deliberately differ; that visible stone grants zero progress, two unedited stones grant one and then two, and V9 preserves the result and both original files across reopen.

## Repeat
```sh
src="$PWD/native-c"
tmp=$(mktemp -d)
mkdir "$tmp/worlds"
cp -a web-reference "$tmp/ref"
cp "$src/qa/field-survival-parity-export_test.go" "$tmp/ref/"
(cd "$tmp/ref" && VF_FIELD_FIXTURE="$tmp/field.txt" go test -run '^TestExportFieldSurvivalParity$' -count=1 -v)
flags='-std=c11 -Wall -Wextra -Werror -O1 -D_POSIX_C_SOURCE=200809L -ffp-contract=off -fsanitize=address,undefined'
cc $flags "$src/qa/field-survival-parity-test.c" -lm -o "$tmp/diff"
cc $flags "$src/qa/field-source-events-test.c" -lm -o "$tmp/events"
"$tmp/diff" "$tmp/field.txt" "$tmp/worlds"
"$tmp/events" "$tmp/provisioned-native.vfs"
node --test web-reference/tests/field-board.test.mjs
```

For the separate frozen-import case, use a new temp directory, copy `field-frozen-edit-export_test.go` to the same kind of fresh `web-reference` copy, then run Go with `VF_FROZEN_FIELD_QA="$tmp" go test -run '^TestExportFrozenFieldOrder$' -count=1 -v`. Compile `field-frozen-edit-test.c` the same way and pass that directory as its only argument.
