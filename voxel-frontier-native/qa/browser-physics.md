# Go-authoritative C locomotion

Run GO=/path/to/verified/go sh native-c/qa/browser-physics-fixtures.sh. The
isolated Go test exercises the live server function Game.stepAt on synthetic
frozen chunks at 20 Hz. The C test compares position, vertical velocity,
horizontal acceleration, knockback, grounded/crouched state and nonlethal
fall damage across eight fixed courses (800 steps).

The callback supplies the world block exactly as Go World.block sees it.
Box, water, shoreline, axis subdivision and movement are standalone; no
renderer, network or Go runtime is necessary. Supply bounded finite positions
and inputs as the authoritative server does. Persist pose state across ticks;
game-specific knock origins, drowning health, movement input leases, AFK,
fall-damage immunity, landing out-of-bounds recovery and death respawn still
belong to the caller. Use 0.05-second integration steps for matching the Go
authority; running the same equations at 60 Hz is not exact parity.
