# Additional clean Native V8 progressions

These fixtures use the public Native APIs only. They create disposable
worlds or continue the exact marker paths from a preceding disposable
fixture. None uses console commands, edits terrain except by actual mining or building,
teleports, grants inventory, or opens the user's personal saves.

Build with e.g.:
    cc -O1 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined qa/clean-modern-iron.c solo.c -lm -o /tmp/vf-iron
Run from native-c with a unique path inside a temporary directory.

- clean-modern-iron.c: fresh seed 39, includes the verified stone route
  and reloads its actual world. Dug a dry supported 14-cell winding mine
  from the stone stairs to a natural three-node iron seam, collected ore,
  made furnace, collected four more logs, made charcoal with planks,
  used some charcoal for a torch and the rest for three ingots, made an
  iron pick and placed torch. Then made a stone sword, hunted a naturally
  spawned animal, picked up its meat, walked back, cooked and ate the
  meal (food 19 → 20), and reloaded. 12,262 real inputs, no deaths.
- clean-modern-fishing.c: fresh seed 23, took three natural logs to
  workbench/wood sword, took naturally spawned sheep's wool to a rod,
  dry-walked to a natural sea bank, waited 2,020 input ticks for a normal
  shallow-water bite, collected one fish and verified rod wear/reload.
  4,320 actual inputs, zero deaths. Supply a clean base path.
- clean-modern-farm.c: pass the previous disposable fishing save
  path (base.23), not a new saved-world name. Walked to natural grass,
  mined to collect seeds, planted young wheat, reloaded the young crop,
  waited the real 90-second growth period, mined and recovered two wheat
  plus seed drops, then reloaded harvest. 7,721 additional real inputs,
  zero deaths.

- clean-modern-deposits.c: pass the prior disposable seed-39 iron save
  (base.39). Dry-walked, excavated separate supported routes, collected
  natural copper and a first diamond, walked back and reloaded both.
  Run with `--portal` to gather a second copper, natural sand and oak,
  smelt glass and ingots at the existing furnace while defending with the
  earned stone sword, craft and place the Rift Stone at (-2,24,2), enter
  the Depths, reload in the realm, then return through its real exit.
  `--portal-only` resumes after the ore save if portal QA was interrupted.
- clean-modern-fortress.c: pass the actual disposable gate save from the
  previous step. Walked 594 natural cells to the fortress near
  (4603,30,-112), verified discovery and reload, retraced the route and
  took the real return gate. 28,166 additional actual input frames, no
  deaths, 20 HP at all logged waypoints. Did not attempt the boss.

The runs are black-box engine action/input checks and do not imply
physical-device UI interaction, performance or live-co-op verification.

Reproduce the linked seed-39 progression (from the `native-c` directory):

```sh
test_dir=$(mktemp -d)
for name in iron deposits fortress; do
    cc -O1 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined \
        "qa/clean-modern-${name}.c" solo.c -lm -o "$test_dir/$name" || exit
done
"$test_dir/iron" "$test_dir/world" &&
    "$test_dir/deposits" "$test_dir/world.39" --portal &&
    "$test_dir/fortress" "$test_dir/world.39"
```
