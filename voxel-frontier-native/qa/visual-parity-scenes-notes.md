# Additional visual acceptance scenes

Run visual-parity-scenes.sh with a new output directory and the pinned Go
compiler/real Chromium executable (CHROMIUM and GO overrides). This runs
fresh authenticated loopback Go worlds, never the live relay or a personal
save. The comparison uses seed 184763, each listed same authority position,
yaw/pitch/clock, authentic native SDL and Chromium WebGL2, and all 49
browser chunks near the desktop camera. Actors are suppressed specifically
to isolate geometry/visual comparisons. Water/glass and cave layouts were
created by identical edits in scratch synthetic files (physical states
checked, not procedural caves), while the rainy village is natural seeded
geometry. Browser alone also ran the WebGL low-memory touch viewport.

Side-by-side PNGs list WebGL on the left and C on the right. Browser images
are fresh authenticated captures; after the latest HUD/inventory changes
the C side was recompiled and recaptured separately rather than repeating
unchanged weather/chunk fetches. Visual differences still exist:
- Rainy meadow village: same roads/structures/trees and day/time, biome +
  village suffix and starting objective present on both. Web voxel clouds
  and longer denser rain, Native shorter sparse streaks; no geometry or
  readability failure at this pose.
- Glass and water: both transparent and depth-readable; Native's panes
  have notably darker, lower-contrast borders in this lighting. A player
  can miss the pane against the sky; improve highlight if not addressed.
- Mossy cave: correct mossy surfaces, held and placed lantern, and torch
  all visible. Native omits the stationary “Под укрытием” badge at this
  tested pose; local floor warmth/shadows differ modestly. The fixture
  compares canonical mossy stone ID 65, not Depths lock ID 64.
- Inventory: latest Native defaults to a working recipe list and has
  affordability, categories, stack amount and manual-grid toggle. Both
  show expected counts/icons for four items. Native and browser layout,
  type, separators and recipe affordances remain visually distinct. Native
  first row displayed untranslated “canvas” in this capture.
- The screenwide numerical RMS readout is diagnostic only. It cannot tell
  quality or usability, especially when UI elements move. Latest native
  paired values: 18.97 village, 28.82 glass/water, 26.82 cave, 34.16 inventory.

## Mobile sanity

Browser 844×430 Chromium emulation: real WebGL2, 9 resident low-memory
chunks, eight action/menu buttons and entire hotbar in bounds; tapping Bag
opened inventory. Native 844×430 QA compiles the real Android UI branch
but displays it on Linux SDL, so this is layout and click-handler coverage,
not APK execution or a physical-device test. The held tool graphic does
not obscure action captions. Logical-to-window and reverse mapping worked
at 844×430. Clicks mapped into the existing affordability toggle, selected
the affordable plank recipe consuming one spruce log and produced four
boards; toggling back switched to the manual grid.

    cc -O2 -std=c11 -Wall -Wextra -Werror \
      -I native-c/vendor/SDL2-2.30.12/include \
      native-c/qa/visual-parity-touch-native.c native-c/net.c \
      -l:libSDL2-2.0.so.0 -lcurl -lm -o /tmp/vf-native-touch
    mkdir /tmp/vf-touch-run
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy /tmp/vf-native-touch \
      /tmp/vf-touch-run/synthetic.save /tmp/vf-touch-run /tmp/vf-touch-run/edits.txt
