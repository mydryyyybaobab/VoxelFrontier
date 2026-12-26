# Crossroads village parity (Native 1.2 release gate)

The current Go/Web release generates Crossroads Gen14 villages. Native's **New
World** menu uses `vf_create_world()` and generation mode 2 (Gen14), while the
explicit historical `vf_open_seed()` API creates Native mode 1. Older Native
worlds, imported/frozen chunks and historical Go layouts are intentionally not
regenerated. The prior 1.1 graphics/Ultra screenshots used the historical API;
this can make the village look wrong even though the current menu already
creates the correct Crossroads layout. The visual QA entrypoints now use fresh
`vf_create_world()` and modern resident activation, not legacy `stock_village()`.
No runtime geometry or save format rewrite was needed.

## Reproduction

Use the authoritative Go Host 1.0 source as exported (release commit
57bede73996945a0c7c082b41ef8bc5a0e947a06) and a verified Go compiler (1.22+).
Copy `village-runtime12-export_test.go` from this QA directory into an **isolated
copy** of that Go source. Run `VF_VILLAGE12_FIX=/absolute/scratch/villages go test
-run '^TestExportNative12NaturalVillages$' -count=1 -v` there. The oracle emits
full, untreated `World.generate` chunks for the actual selected natural sites,
not paint-stage or digest-only fixtures. The current exporter walks near-origin
cells first; all 32 biome/facing pairs are selected across seeds 6042 and 6257.

Compile `village-runtime12-test.c` through the same Native implementation as
other client-including QA tests, with SDL2, libcurl, and the engine support
objects required by the release. Run it with `SDL_VIDEODRIVER=dummy` and the
arguments `villages.txt villages.bin /absolute/scratch/new-world-base
/absolute/scratch/screenshots`, creating the two ordinary parent folders first.
It invokes `vf_create_world()`, compares exact `vf_chunk()` byte arrays and
site metadata, verifies nearby resident roles and offers, captures a controlled
camera below the cloud layer for each biome, and closes/reopens each newly
created world. It never uses an existing player save. The camera positions are
QA views of natural generation, not a manual survival traversal or a teleport
claim. World edits are not granted and actual user saves/Render are untouched.

The archived 1.1 source was also independently checked using outer-cell-first
selection, seeds 0 and 1: 32 sites, 1231 chunks, 20,168,704 exact bytes, 267
resident offers. The near-origin-first run returned 32 more sites, 1218 chunks,
19,955,712 exact bytes, 268 offers. Each run covered all 8 biome kits × all 4
rotations and 8 houses per site, with full surrounding chunk bytes (road,
houses, civic structures, well, garden, ramps, underlying terrain). Both passed
UBSan. Current Go trajectory fixtures regenerated and compared native
resident positions/yaw at sampled ticks (16 villages, 135 offers, 1600 ticks,
352 sampled poses), as well as native Use/trade, danger, paired-door refuge and
release. The stale test helper call modern_zombie_step was updated to the
current modern_animal_step implementation. Corrected modern graphic and Cinema
fixture runs also passed. No claims are made about rare overlapping villages
or untested arbitrary seeds.

Convenient verified **seed 6042**: cherry village X45 Z-50 and desert village
X-54 Z-44, only 99.18 blocks between centers. Create a **new** world with
that seed and enable Coordinates under settings. This is not a request to
replace an existing save.
