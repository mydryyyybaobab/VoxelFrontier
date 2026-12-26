# Native standard 3D versus web standard 3D, same-seed spawn

Reproduce with Python Playwright + Pillow, Chromium with WebGL2, SDL2 and a
Go compiler. Specify the runnable binary if the platform chromium wrapper
is missing the actual executable. Use an output path that does not exist.

    CHROMIUM=/path/to/chromium GO=/path/to/go sh native-c/qa/visual-parity-fixtures.sh /tmp/vf-new-comparison

The fixture builds both entries from the working trees, serves only a throwaway
save over loopback, and signs in through the web solo form with seed 184763.
The browser routes only loopback requests and pins camera, clock and sky
weather in its in-memory copy of the app. No browser origin, source checkout,
existing player save, live game, uploaded build or deployed server is changed.
Both captures suppress transient entities so they depict identical initial
terrain. The 960×540 Linux C side captures its SDL render entry; the browser
uses actual Chromium WebGL2, with all 49 spawn chunks loaded. It confirms
same spawn at (-9.5, 24.01, -11.5) before replacing the camera; both are
then fixed at eye 1.62, yaw ~0.65, pitch ~-0.12, time 150 (noon).

The retained screenshot pairs show **browser left, C right**.

- The acacia trunk, big canopy outline, contours immediately around the
  player, colors/tiles and projected hand/toolbar arrangement visibly align.
- Appearance is **not** exact. Native distant vegetation silhouettes differ
  in places even with all web chunks present; likely boundaries related to
  fog/view distance or sampling, not proof of different generator bytes.
  Native near-ground/leaf sampling visibly shows harsher pixels and mip
  bands, while web foliage and grass show different detail at the same pose.
- The default HUD differs in visible content: web shows biome/day and the
  first objective, while Native also shows explicit coordinates and nearest
  settlement and omits the first objective. Text weight/font, card and
  separator styling differ. Do not declare UI parity from this comparison.
- World-only pixels: 112,149 of 518,400 exactly RGB equal; RMS 14.36/255.
  Full HUD pixels: 102,972 exact; RMS 22.63/255. These are a diagnostic for
  this frame only, not an overall completion percentage.
- Remaining untested visuals: rainy forest/village, transparent near glass
  and water, lantern-lit cave, inventory, sprites/player movement, small
  Android viewport and physical GPUs. This harness is standard 3D only,
  independent of the Canvas eye-fixture verification.
