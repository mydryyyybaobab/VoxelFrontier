# Native 1.3 — Balance generation QA

Native solo new worlds use Gen15 by default (VF-C-10 / VGEN1 15). Existing Native Gen14 and older saves, imported immutable VF-C-9 bases, Go/Web and cooperative authority remain unchanged. V10 is deliberately rejected by 1.2 rather than reinterpreted. No real user save was opened or modified. Native 1.3 supports no Classic creation switch in the UI; the internal C API vf_create_classic_world exists for compatibility fixtures only.

New worlds retain existing Crossroads village layout 14, biome materials, roads, houses, gardens and resident roles. Terrain is smoother, starter land gradually merges into the original-scale climate, and two opposing seed-dependent natural starter trees are guaranteed by the base generator. Deterministic regional quotas spread ores more evenly; deep diamonds stay rare. Each structure family's candidate spacing is tightened; camps and survey stations are less frequent. Structures still depend on terrain suitability, so no universal nearest-village distance is promised.

## Measured sample
Seeds: 0, 1, 39, 42, 76, 6042, 184763, 4294967295. Each mode: 524,288 terrain sample points, 48 ore regions (64x64), 768 base chunks; candidate sites across each seed's finite map. Values are samples, not independent full gameplay runs.

| Metric | Classic (Gen14) | Balance (Gen15) |
| --- | ---: | ---: |
| Land | 69.97% | 71.09% |
| Mean elevation difference over 8 blocks | 0.866 | 0.705 |
| Elevation delta >3 blocks | 1.80% | 1.60% |
| Village count, all 8 seeds | 1659 | 2019 |
| Camps | 3056 | 2315 |
| Survey stations/observatories | 2559 | 1939 |
| Minimum sampled same-family separation in blocks (village/camp/station) | 81/52/45 | 105/81/84 |
| Diamond blocks above Y8 in sampled base chunks | 31 | 0 |

All seven land biomes plus ocean sampled. Snow share among land points fell from 48% to 33%. Biome samples (meadow forest desert acacia birch cherry snow ocean): Classic 49622 43294 35233 20996 26255 15511 175925 157452; Balance 54525 48939 58134 26108 30761 29820 124422 151579.

Ore order coal/iron/gold/diamond/redstone/copper, occurrence per 1000 stone + ore:
- Classic: 0.497 / 0.927 / 0.216 / 0.033 / 0.377 / 0.047.
- Balance: 0.534 / 0.839 / 0.258 / 0.026 / 0.377 / 0.061.
- Empty sample regions: 1/0/2/13/0/12 → 1/0/1/10/0/9.
- Relative region variability (CV): .597/.453/.575/1.061/.533/.873 → .436/.397/.442/.856/.456/.698.
Two real starter tree trunks verified in each sampled seed's composed world, not just predicted by coordinates.

## Actual survival
Seed 6042, public input/update API, no item grants, console commands or teleport, no deaths, zero user saves. Spawn (.50,27.01,.50). Harvested 4 natural logs; crafted planks, sticks, bench, wooden pickaxe and doors; dug cobble, crafted stone pickaxe, saved/reloaded (2299 input frames). Extended survival dug a natural staircase and crosscut, mined three natural iron ore at X19 Y16 Z7–9, returned to surface, followed a 99-cell walk to the generated cherry village X57/Z−62, saw two residents, discovery persisted. Total 9111 input frames, 6812 additional frames. This is scripted actual gameplay inputs with real world physics/inventory, not a human manually playing. Separate screenshot comparison uses controlled camera positions in actual SDL renderer, seed6042, Classic village X45/Z−50, Balance X57/Z−62; not screenshots of a user's save.

## Compatibility and controls
- Balanced save suite: same seed exact chunks, independent worlds, save/reopen, edit/inventory persisted, selector marker, old Classic unchanged, unknown VGEN1 16 refused read-only.
- check-linux.sh (15 groups) and qa/check-current-ui.sh (17 groups) passed including actual new-world UI, old world reopen, door, chest, recipe, settings, rendering and solo mechanics.
- Classic Go oracle validation after final freeze: 32 generated natural village sites, 8 biomes x 4 directions, seeds 6042 and 6257, 268 resident offers, 1218 complete equal chunks / 19,955,712 bytes. These are generated fixtures, not 1218 manual visits.
- Windows macro correction near -> near_tree is purely a local variable rename; runtime freeze manifest SHA256 c3593071dbbcd9195d4f3c32c9049b0ad9e20243a4a930b6ece7d3ad1974e602.
- Linux actual SDL UI verified. Windows cross-build and Android build package separately; no physical Windows/Android device play test in this environment. No Render or Go production deployments.

## Reproduction
From source root on Linux, with development SDL2 toolchain and C compiler:
- `cc -O2 -std=c11 -fsanitize=undefined -fno-sanitize-recover=all -ffp-contract=off qa/balanced-generation-test.c -lm -o /tmp/vf-balance-metrics && /tmp/vf-balance-metrics`
- `cc -O3 -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -ffp-contract=off qa/balanced-natural-expedition.c solo.c -lm -o /tmp/vf-balance-expedition` then run against a fresh empty scratch world directory. The test embeds the natural starter stage.
- Source: qa/balanced-save-test.c, qa/balanced-natural-survival.c, qa/balanced-world-capture.c, qa/balance-create-ui-capture.c, qa/check-balance-linux.py and qa/village-runtime12-test.c.
