# Combat feedback checks

The bridge exposes accepted hit and strike sequences, amount and critical
status. Depths actors expose the cue currently held by their actual attack
state machine and its saved target; projectile pitch is used for the trail.
The client binds its first state as its baseline and renders each subsequent
increasing sequence once. The damage flash/amount last about 650ms, like
the web client; camera shake still respects the native setting. Visual cues
are approximate line/ring treatments, not replacement baked attack rigs.

- combat-native-test.c: disposable V8 gameplay fixture, actual archer wind-up,
  arrow flight and damage, absence of feedback during AFK/Grace, critical
  strike and duplicate suppression.
- combat-wire-test.c: Go-shaped snapshots through the actual Native parser,
  including a telegraph target and projectile pitch, old and duplicate states.
- combat-render-test.c: true native software 3D/2D/ISO rasterizers and SDL
  dummy/software HUD; checks changed cue pixels and damage flash.
- door-render-regression.c: all eight open/orientation/lower+upper door IDs
  compare thin ISO facet geometry and actual 3D/2D ray visibility along both
  axes. Server and local collision were already checked in door-api-regression.c.

Build with -O1 -std=c11 -Wall -Wextra -Werror -fsanitize=undefined.
The solo-only fixture includes solo.c and needs -lm. The wire fixture includes
net.c and additionally needs the vendored SDL include and system SDL/cURL.
The render and door fixtures both include client.c and need solo.c and net.c
linked, with SDL_VIDEODRIVER=dummy where no desktop is available.
