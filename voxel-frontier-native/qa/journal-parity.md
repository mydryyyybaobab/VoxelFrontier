# Native expedition journal

J (desktop) or the separate journal control (Android) opens the list, newest
first. Click/tap a row to return to that discovery. Wheel, Page Up/Down and
Prev/Next page across all 32 retained marks. R still starts a route to the
newest mark. Every row repeats its kind and XYZ, and the active route shows
as «По пути». Without a compass anywhere in the backpack, a route is denied.
A Depths heading reflects the current progress without treating it as a
compass destination.

Native solo resolves the complete Go-formatted ID against this player's
discoveries rather than trusting supplied coordinates. Co-op receives the
server journal and sends that exact ID; Go remains authoritative, and an
active route changes only when the Go snapshot acknowledges the operation.
The in-memory VFState change adds no disk schema fields; Native and imported
formats already store the ordered marks with all three coordinates.

`sh native-c/qa/journal-fixtures.sh` runs the local UBSan checks: synthetic
solo with oldest and middle route selection, unknown ID refusal, compass
requirement, save/reload, and no duplicate upon arrival; snapshot JSON
parsing with malformed coordinates and exact outbound action ID. This is
not a real relay or Android device test. Native layout is a paginated overlay
rather than reproducing HTML dropdown geometry literally. Target-device
input and mixed-client persistence still require the separate release gate.
