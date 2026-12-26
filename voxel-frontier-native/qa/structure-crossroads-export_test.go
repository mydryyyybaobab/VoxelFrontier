package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

// The isolated Go oracle is instrumented by structure-crossroads-fixtures.sh
// to stop after the production function's grading, deck and paving pass.
var vfCrossroadStopAfterRoads bool

func TestExportStructureCrossroadsParity(t *testing.T) {
	path := os.Getenv("VF_CROSSROAD_FIXTURES")
	if path == "" {
		t.Skip("set VF_CROSSROAD_FIXTURES")
	}
	f, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	out := bufio.NewWriter(f)
	vfCrossroadStopAfterRoads = true
	t.Cleanup(func() { vfCrossroadStopAfterRoads = false })
	roles := map[string]int{"smith": 1, "cottage": 2, "hall": 3, "barn": 4, "inn": 5, "bakery": 6, "store": 7}
	rows, changed := 0, 0
	for i, bio := range []string{"meadow", "forest", "desert", "acacia", "birch", "cherry", "snow", "ocean"} {
		covers := [4]int{}
		for n := 0; n < 48; n++ {
			w := loadWorld("")
			w.Seed = uint32(n*723 + (i+7)*131)
			if n%11 == 0 {
				w.Seed = ^uint32(0) - uint32(n)
			}
			x, z := (n*53+i*23)%1700-850, (n*97+i*11)%1800-900
			y := w.terrain(x, z)
			if bio == "ocean" {
				y = Sea + 1
			}
			v := Village{X: x, Y: y, Z: z, Biome: bio, Layout: crossroadGen}
			plan := villagePlanAt(v)
			if covers[plan.turn] >= 3 {
				continue
			}
			covers[plan.turn]++
			ph := fnv.New64a()
			fmt.Fprintf(ph, "%d|", plan.turn)
			for _, h := range plan.houses {
				fmt.Fprintf(ph, "%d,%d,%d,%d,%d,%d,%d;", h.X, h.Z, h.W, h.D, h.H, h.Facing, roles[h.Kind])
			}
			fmt.Fprint(ph, "|")
			for _, a := range plan.lanes {
				fmt.Fprintf(ph, "%d,%d,%d,%d;", a.X1, a.Z1, a.X2, a.Z2)
			}
			fmt.Fprint(ph, "|")
			for _, a := range plan.fields {
				fmt.Fprintf(ph, "%d,%d,%d,%d;", a.X1, a.Z1, a.X2, a.Z2)
			}
			fmt.Fprint(ph, "|")
			for _, p := range plan.destinations(v) {
				fmt.Fprintf(ph, "%d,%d,%d;", p.X, p.Y, p.Z)
			}
			hx, hz := floorDiv(x, CS), floorDiv(z, CS)
			for cz := hz - 2; cz <= hz+2; cz++ {
				for cx := hx - 2; cx <= hx+2; cx++ {
					c := &Chunk{}
					for i := range c.Data {
						c.Data[i] = byte((i*31 + i/71*7 + 101) % 74)
					}
					pre := *c
					put := func(x, y, z int, b byte) {
						x += v.X
						y += v.Y
						z += v.Z
						if floorDiv(x, CS) == cx && floorDiv(z, CS) == cz && y >= 1 && y < Height {
							c.Data[offset(local(x), y, local(z))] = b
						}
					}
					w.buildCrossroadVillage(c, cx, cz, v, plan, put)
					if pre != *c {
						changed++
					}
					bh := fnv.New64a()
					bh.Write(c.Data[:])
					fmt.Fprintf(out, "%d %d %d %d %d %d %d %016x %016x\n", w.Seed, i+1, x, y, z, cx, cz, ph.Sum64(), bh.Sum64())
					rows++
				}
			}
		}
		for f, n := range covers {
			if n < 3 {
				t.Fatalf("%s facing %d had %d cases", bio, f, n)
			}
		}
	}
	if err = out.Flush(); err != nil {
		t.Fatal(err)
	}
	if err = f.Close(); err != nil {
		t.Fatal(err)
	}
	t.Logf("%d crossroad plan and prefix-overlay fixtures (%d changed)", rows, changed)
}
