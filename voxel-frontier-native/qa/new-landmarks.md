# Crossroads landmark and chest parity

`new-landmarks.inc` follows Go's first-nearby landmark order and compass
selection, including world-to-cell floor division, exact address equality,
visited filtering, tie-sensitive Go hypot rounding, and arrival radii.
Selectors use live BPWorld callbacks (not guessed generation flags).
The map marker functions concern the overworld; Depths landmark labels and
progression belong to the Depths runtime.

`new-loot.inc` reproduces the Go procedural chest inventory, not profiles
or save restoration. Only populate a newly initialized natural chest; a
player-built empty chest and an already stored (possibly deliberately emptied)
chest must stay as stored. Emit the third-party Go RNG license with sources
and binaries that include the port.

From the common source root:

    GO=/absolute/path/to/go sh native-c/qa/new-landmarks-fixtures.sh

The script copies the authoritative Go game source to scratch, exports
real responses without accessing user data and compares the landmark types,
three sequential nearest-survey calls with prior discoveries, exact arrival
constraints, chest type and all 27 chest slots (item/count/durability).
It exercises five seeds including 0 and 4294967295. The generic chest loot
cases use coordinate queries to test the default pool without requiring the
coordinate to be a chest; camp and survey cases use their real positions.
