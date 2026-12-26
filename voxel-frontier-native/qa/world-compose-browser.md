# Composed voxel-generation parity gate

Run from the project worktree:
    GO=/path/to/verified/go sh native-c/qa/world-compose-fixtures.sh

The script copies the latest Go reference to a fresh scratch folder. It writes no game saves. It takes two digests from the actual Go source: a dynamically copied generator with exactly one line omitted (village writes, **not** village protection/selection), and the unmodified full generator. C runs the same comparisons with cave-mouth/structure vetoes, three cave modes, both tree variants, real biome villages, camps, station migration flags, stored edits, frozen bypass and latest/legacy Depths. Digests use deterministic per-chunk FNV-1a over all 16,384 bytes. The fixture values for frozen chunks and stored edits are synthetic.

`bp_chunk` distinguishes generated/frozen/unsupported. The village generator is exact for the current Crossroads layout and it refuses earlier layouts where applicable; the caller must not use the output on `BP_NEEDS_LEGACY`. Callbacks must consistently supply frozen availability, frozen bytes, migration flags and indexed edits. New worlds use no historical flags; old Native-C worlds cannot be treated as Go Depths saves. Add a bounded cache and carry exact save migration/player behavior before enabling in the normal gameplay path.

The separate cache QA in world-compose-cache-test.c checks the tested 64-entry
set-associative cache. Reset it at world close/open. Keep transient edits out
of the chunk cache or explicitly bump its epoch if edits are part of its callback.
