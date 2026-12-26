# Clean start, Native solo V8

Run from native-c on a disposable directory:
    scratch=$(mktemp -d)
    cc -O1 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined qa/clean-modern-survival.c solo.c -lm -o "$scratch/test"
    "$scratch/test" "$scratch/world"

This is a black-box engine test compiled against solo.h. It creates a
new seed-39 world through vf_create_world, starts at (0.5, 24.01, 0.5),
walks and aims through vf_tick, and performs the normal actions through
vf_action. No direct engine state changes, teleports, console, planted
fixtures, inventory grants, or user saves. The waypoint numbers describe
a real route through the seed, not a prebuilt world.

Verified in 2,720 input frames without deaths: walked to the natural
oak at (1,24,-2), mined and physically collected four logs; made boards,
sticks and a workbench; placed and used the workbench to make a wood pick
and two doors. Digging an eastbound stair along z=2 reached naturally
generated stone at (6,19,2), (7,19,2), (8,19,2). Physically collected three
cobble, returned up the excavated staircase, crafted a stone pick and
placed and opened the door at (0,24–25,3). Reloaded the exact save and
verified both open panels plus the inventory. The test does not claim
desktop UI input, phone/Windows runtime, or a new co-op session.
