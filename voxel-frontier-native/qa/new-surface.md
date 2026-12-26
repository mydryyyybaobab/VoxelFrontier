# Surface mob parity slice, Native V8

The fresh modern world has 24 bounded surface slots (3–26), four disjoint
Depths encounter slots (27–30), and three reserved resident slots. Legacy
save schema and legacy gameplay continue on the other branch. Runtime
mob state is transient just as in the web server.

The spawn decision matches Go's one-player draw sequence and exact spawn
interval/biome/height/radius/zombie grouping/collision/limits. Pig, sheep
and zombie motion run at 20 Hz with Go box physics and common RNG, including
visibility target choice, remembered positions, chase, aggro/flee and the
same knockback/cooldown constants. Surface villagers remain bounded by
the C village runtime's resident provision. Solo still uses its own lifecycle
and damage orchestration for death, AFK and changing realms. No parity claim
for arbitrarily long random histories, exact UI or multiplayer simulation.
Go continues to be authoritative in actual co-op.

## Testing

Copy the corresponding *_export_test.go into an isolated Go reference
folder, then run TestExportNativeSurfaceSpawn with VF_SURFACE_FIXTURES
set to a scratch output, or TestExportNativeSurfaceMotion with
VF_SURFACE_MOTION_FIXTURES set likewise. Compile the paired C test with
C11, strict warnings, UBSan and libm, then supply a disposable save path
and the Go oracle path. Verification: 87 spawn cases (39 accepted) with
matching outcome, RNG, exact coordinates, role, yaw and HP. The motion suite
replayed 320 ticks comparing pig wander, sheep hit/knock/flee, zombie chase
and remembered target coordinates, vertical velocity, RNG, timers and yaw.
One test filled all 31 actor slots and confirmed no guarded-realm overwrite.
