# Current Go Depths progression adapter

Include ../new-depths-runtime.inc in the world_gen=2 implementation only.
Its state is independent of the old C DepthRun format. Keep older saves in
the old coordinate system. Co-op remains Go-host authoritative.

Supply NDEnv box/wet/spawn callbacks and an all-or-nothing bag callback.
Gate use requires the actual raycast hit to be a gate block; only the
canonical Depths gate exits. Apply the returned position/yaw and reset
motion, dive state, stance, station, fishing and target; set 5 seconds of
grace. For death, call nd_return_point then clear has_back/yaw but keep
progress. Fixed blocks from nd_fixed supplement the ld_locked bedrock.
Before opening the native fortress chest, require d.defeated. Discovery
checkpoints are derived from seed/legacy, not absolute magic coordinates.

Call nd_can_wake only for active players. Tick encounter cooldowns even
while on the surface, and check the encounter slot is unoccupied. Try
nd_spawn_candidate indexes 0–6 in order using engine occupancy; start with
.75+.35*index seconds of cooldown. Use nd_kill for progression and spawn
the returned loot via normal world drops, not directly into the bag.
The C engine still needs timed cues, projectiles, leash/movement, arena AI
and persistence integration; this adapter is not a playable feature by
itself. Clue blocks are already present in the generated realm.

Tests: compile new-depths-test.c with C11, strict warnings and UBSan.
For independent actual-Go coordinate comparison, copy
new-depths-export_test.go into an isolated Go reference copy and invoke
TestExportNativeDepthsProgress with VF_DEPTHS_PROGRESS_FIXTURES set to an
absolute temporary file. Compile new-depths-diff.c with C11 and point it
at that file. Tested 22 recent/legacy seeded layouts, 154 coordinates;
synthetic play-state test exercised 100 current-layout seeds.

## Integration update

The current-generation native solo path now connects these progression
functions through depths.inc. V8 stores progression separately while V1–V7
retain their previous representation. qa/new-depths-runtime-test.c
includes the real solo runtime and reopens a disposable V8 save. The combat
bridge currently uses bounded simple chase and timed direct line-of-sight
hits; it is **not** ported Go projectile, movement, or attack-cue parity.

## Combat follow-up

Modern C Depths now advances combat at 20 Hz. The implementation uses the
Go encounter amplitudes, windups, cooldowns, line-of-sight ray and swept
player-box collision. It uses the ported Go box movement for chases,
fallback routing, knockback, and ledge jumps. The earlier direct-ray
approximation described above has been removed for modern play.
Legacy C saves retain their own three-guard era flow.

For the projectile differential copy new-depths-flight-export_test.go to
an isolated Go tree, then invoke TestExportDepthsFlight with VF_DEPTHS_FLIGHT
set to an absolute scratch fixture path. Compile new-depths-flight-diff.c
against libm with C11/Ubsan; pass it a disposable V8 save path followed by
the fixture path. The original Go tick and the native runtime match 350
comparisons (seven scenarios) for positions, lifespan, hit/blocking and
health. Encounter combat timing has not yet been independently replayed
against Go. Native scene rendering and the hit-interruption hook are
separate from this file's simulation. The native C game continues to use
its existing player damage/drop/AFK orchestration and shared Go co-op host.
