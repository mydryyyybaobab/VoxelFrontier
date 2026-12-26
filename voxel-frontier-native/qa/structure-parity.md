# Native structure-stage parity

These headers are parity components, not an active solo terrain change. They
use browser-authoritative terrain/block IDs and require real save migration
state instead of silently treating occupied worlds as new ones.

| Layer | Native interface | Fixture scope |
| --- | --- | --- |
| Camps | `structure-camps-browser.h`: candidate, ordered vicinity, chest, proximity veto, complete terrain overlay | 13,318 chunks (5,007 changed), Go frozen and settlement vetoes. |
| Village selection | `structure-villages-browser.h`: all historical site selectors, 14+ ocean sites, saved layouts and legacy sites, `sv_camp_world` composition | 424,128 cell/neighborhood pairs, including 113 ocean, 53,965 dry sites, 2,048 legacy visits, 3,189 layout overrides and 293,320 composed camp visits. |
| Crossroads geometry prefix | `structure-crossroads-browser.h`: exact current-generation plan (roads, houses, doors/facing, fields and NPC destination list), grade/harbor deck/road paving pass | 2,400 chunks (1,694 changed), all 8 biomes, all 4 orientations, 3 independent plans per combination. |
| Crossroads civic/building pass | `structure-crossroads-sites.h`: all civic sites, wells, fields and houses (generated compact C paint tables) | 10,062 chunks (5,576 changed), all 8 kits, 7 roles, 4 facings; 224 rotated house table invariants checked during generation. The same 10,062 fixtures additionally match the entire Go village overlay, with C stages composed in order. |

## Checks

Run from this directory, for example:

```sh
for layer in camps villages crossroads crossroads-sites crossroads-ramps; do
  cc -O2 -std=c11 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=undefined \
    "structure-$layer-test.c" -lm -o "/tmp/structure-$layer-test"
  "/tmp/structure-$layer-test" "structure-$layer-fixtures.txt" || exit
done
```

Regenerate the camp and village oracle fixtures by copying the applicable
`structure-*-export_test.go` file under an underscore-separated test filename
into a fresh copy of the **Go** game directory, then setting absolute output
paths and running the corresponding tests:
`VF_CAMP_FIXTURES=/abs/path/structure-camps-fixtures.txt go test -run ^TestExportStructureCampParity$ -count=1`
and
`VF_VILLAGE_FIXTURES=/abs/path/structure-villages-fixtures.txt go test -run ^TestExportStructureVillageParity$ -count=1`.
For the Crossroads prefix, run `sh structure-crossroads-fixtures.sh /path/to/Go/source`
(`GO` overrides the Go binary); it probes the actual function at the exact
grade-to-building transition in an isolated scratch copy.

For new worlds, explicitly provide callbacks returning no frozen cells and
empty cell state. For imports, feed the real frozen chunks, preserved layout
overrides, harbor veto and legacy sites from the decoded save. No native cache
has been added here; a runtime site cache should invalidate on migration changes.
Still required for all-generation village parity: historical geometry and full
terrain-stage/save migration integration.

The Crossroads exits are in `structure-crossroads-ramps.h`: `sr_build`
runs after houses/grounds, matching Go, and `sr_protect` records a persisted
road veto for edits/occupancy at formerly impassable, modified approaches.
The C fixture checks that existing real approach near (-1515, 1353) and the
adjacent untouched outside position. The isolated Go suffix exporter covers
14,886 chunks (2,698 changed, including ocean exits), with nine actual steep
approaches run as repaired, vetoed, and frozen, matching every grade and chunk
digest. Regenerate with `GO=/path/to/go sh structure-crossroads-ramps-fixtures.sh`
and verify `structure-crossroads-ramps-test.c` as above.

Assembly order for latest **new** worlds:
topography/ores + trees → woven caves (site vetoes) → legacy cave structures →
village grade/deck/roads → village well, communal site, gardens and houses
(`ss_build_sites`) → village ramps → camp overlay → survey station overlay → user edits. At the
village stage call `sv_visit_villages`, using the Go frontier 42-block
axis-aligned filter and excluding `legacy` entries for rendering. Branch on
layout; the functions in these files provide full geometry for camps and current
Crossroads villages, not for historical villages. On Crossroads sites apply
`sx_land_and_roads`, `ss_build_sites`, and then `sr_build`. To regenerate
Go-backed civic and house tables and their differential oracle, run
`GO=/path/to/go sh structure-crossroads-sites-fixtures.sh`. The tables retain
explicit Air writes and runtime C preserves actual garden and house order.
Original frozen chunks bypass new generation; feed their presence into each
selector even on neighboring non-frozen chunks. Migration must feed
`sr_protect` relevant occupied positions before filling new exit terrain.
