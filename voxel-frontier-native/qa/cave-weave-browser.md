# Woven cave stage parity (not active in the native game)

`cave-weave-browser.h` ports the current Go `cave_weave.go` exactly for the
standalone terrain parity pipeline. It consumes the output of the Go-equivalent
base terrain and foliage stage. Call `bw_carve` before classic caves, villages,
camps, survey stations or world edits. Do not use it for older cave layouts.

The caller must supply a `BWProtected` callback for the mouth exclusion at anchor
world coordinates. A true value reproduces the Go union of its frozen-chunk
collar and its village/camp/survey-site collars. Until that structure engine is
exact, this module must remain inactive; a null callback rejects the stage.

The differential fixture was exported from the original Go engine. It compares
base chunks, active state and all 256 ranked cave columns, and the carved chunk.
The export includes Gen 14, seven seeds, world edges, negative and zero
coordinates, and scenarios with frozen chunks. Successful carving preserves
the original Go ordering of eligible displaced ore and nearest-cell relocation.

Run from the repository root:

```sh
cc -O2 -std=c11 -Wall -Wextra -Werror -ffp-contract=off \
   -fsanitize=undefined -fno-sanitize-recover=all \
   native-c/qa/test-cave-weave.c -lm -o /tmp/vf-test-cave-weave
/tmp/vf-test-cave-weave native-c/qa/cave-weave-browser-fixtures.txt
```

To regenerate the fixture, copy the Go project into a `go` directory beside
a `qa` directory, copy `export_cave_weave_test.go` into `go`, and run
`go test -run '^TestExportWeaveParity$' -count=1 -v` there.
