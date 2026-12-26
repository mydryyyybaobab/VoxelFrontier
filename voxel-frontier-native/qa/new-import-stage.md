# Native import activation handoff
`native-c/new-import.inc` is deliberately not wired into `solo.c`. Include it after the engine's world, actor, inventory, route/field and save-dependent structs (after `spawn`, before the imported open entry point is appropriate). It compiles against unmodified solo in the provided test.

1. Parse the explicitly selected offline backing (`LIArchive`, see `legacy-save-import-portable.md`). Keep it resident until close; the bridge references immutable frozen bytes in it. Archive parsing and `ni_prepare(archive,&stage,msg)` must happen before any active state or new persistent file is replaced. The heap-resident stage contains the cache, bridge, mapped values and unsupported-metadata sidecar; its address stays stable.
2. The caller handles selecting a **new** destination, resetting transient world state, choosing appropriate runtime save version/path and subsequently committing. Call `ni_apply(stage)` only with `on==0`, after initialization. It sets parity terrain and maps selected player and storage/route/progression into current Native locals. The entry point should initialize caches/actors/idle state around it, restore post-import delta, populate actors/re-evaluate aim, then set `on=1`. Do **not** call `parity_setup` or `eco_init` after `ni_apply`: they would wipe the imported terrain/crop state. To close, reset `parity_world`/cache before freeing the stage, and free the stage before freeing its archive; existing solo save paths must never default to rewriting this archive.
3. Save paths must preserve both the immutable binary backing and the new mutable Native delta. `edit[]` starts empty intentionally and needs its own capacity/version checks. The Native layer's `ni_base_edited` allows code that distinguishes natural vs player-placed blocks to consider inherited edits too. `ni_apply` seeds water from inherited fluid/air changes using the same finite queue; normal delta water restoration remains necessary on reopen. Legacy lower-world bounds and sites must use `parity_world.depths_legacy` and terrain/biome reads `parity_world.villages.gen`. New/imported exact mode currently both use `world_gen=2`; that is not sufficient by itself to reconstruct an imported backing from an ordinary VF-C-8 save.

Mapped and validated: position/HP/food/oxygen/bandage/time, all player slots and durability, 27 runtime slots per chest, three kiln stages/timers, crop absolute growth time, drop age/velocity, Depths and survey/field state. If any Go chest has a populated tail beyond slot 26, storage is over budget, a position intersects terrain, or a record cannot be represented, the stage refuses with an explicit message instead of silently deleting contents. It intentionally leaves unsupported offline-only metadata such as name and Go survival flags/death count in the archive/stage; runtime has no exact counterparts. Rewriting the archive from runtime will need to preserve sidecar fields, update supported ones, and intentionally retain or update fields such as offline death count. Avoid moving player into water/unsafe terrain if the eventual integrated workflow opts for Go-style explicit repair instead of refusal.

## Real synthetic Go archive test
```sh
src="$PWD/native-c/qa"
tmp=$(mktemp -d)
cp -a coop-tuning/voxel-frontier "$tmp/reference"
cp "$src/new-import-stage-export_test.go" "$tmp/reference/"
(cd "$tmp/reference" && VF_STAGE_QA="$tmp" go test -run '^TestExportNativeImportStage$' -count=1 -v)
cc -std=c11 -O2 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined "$src/new-import-stage-test.c" -lm -o "$tmp/test"
"$tmp/test" "$tmp/stage.json"
```
The test passes through actual Go serialization, C portable backing export to a temp stream, archive reload, preflight and runtime assignment on legacy Depths. It checks capacity/conflict refusal without mutating runtime globals and does not open a persistent Native save. No user worlds are used.
