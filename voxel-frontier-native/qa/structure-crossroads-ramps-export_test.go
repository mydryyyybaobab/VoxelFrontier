package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

func TestExportStructureCrossroadRampsParity(t *testing.T) {
	path := os.Getenv("VF_RAMP_FIXTURES")
	if path == "" {
		t.Skip("set VF_RAMP_FIXTURES")
	}
	f, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	out := bufio.NewWriter(f)
	rows, changed, repair := 0, 0, 0
	putFixtures := func(w *World, v Village, i, mode, vetoSide int) {
		x, y, z := v.X, v.Y, v.Z
		p := villagePlanAt(v)
		fx, fz := 0, 0
		if mode == 1 {
			w.crossroadRoadVeto = map[crossroadRoadKey]bool{roadKey(v, vetoSide): true}
		} else if mode == 2 {
			sign, shift := roadShift(v, vetoSide)
			a, b := rotated(35*sign, shift, p.turn)
			fx, fz = floorDiv(x+a, CS), floorDiv(z+b, CS)
			w.frozen[ChunkKey{fx, fz}] = &Chunk{}
		}
		sh := fnv.New64a()
		repaired := 0
		for s := 0; s < 2; s++ {
			g, ok := w.dryCrossroadGrade(v, p.turn, s)
			if ok {
				repaired++
				for _, row := range g {
					fmt.Fprintf(sh, "%d,%d,%d;", row[0], row[1], row[2])
				}
			} else {
				fmt.Fprint(sh, "-;")
			}
		}
		repair += repaired
		seen := map[ChunkKey]bool{}
		for side := 0; side < 2; side++ {
			sign, shift := roadShift(v, side)
			a, b := rotated(30*sign, shift, p.turn)
			uc, vc := floorDiv(x+a, CS), floorDiv(z+b, CS)
			for cz := vc - 1; cz <= vc+1; cz++ {
				for cx := uc - 1; cx <= uc+1; cx++ {
					k := ChunkKey{cx, cz}
					if seen[k] {
						continue
					}
					seen[k] = true
					c := &Chunk{}
					for i := range c.Data {
						c.Data[i] = byte((i*31 + i/71*7 + 101) % 74)
					}
					pre := *c
					put := func(x, y, z int, b byte) {
						x, z = rotated(x, z, p.turn)
						x += v.X
						y += v.Y
						z += v.Z
						if floorDiv(x, CS) == cx && floorDiv(z, CS) == cz && y >= 1 && y < Height {
							c.Data[offset(local(x), y, local(z))] = b
						}
					}
					w.vfCrossroadRamps(v, p, put)
					if pre != *c {
						changed++
					}
					h := fnv.New64a()
					h.Write(c.Data[:])
					fmt.Fprintf(out, "%d %d %d %d %d %d %d %d %d %d %d %d %016x %016x\n", w.Seed, i+1, x, y, z, mode, vetoSide, fx, fz, cx, cz, repaired, sh.Sum64(), h.Sum64())
					rows++
				}
			}
		}
	}
	for i, bio := range []string{"meadow", "forest", "desert", "acacia", "birch", "cherry", "snow", "ocean"} {
		for n := 0; n < 100; n++ {
			w := loadWorld("")
			w.Seed = uint32(n*518 + (i+13)*171)
			x, z := (n*31+i*23)%1720-860, (n*97+i*43)%1900-950
			if n%11 == 0 {
				x, z = -Limit+(n%37), Limit-1-(n%37)
			}
			y := w.terrain(x, z)
			if bio == "ocean" {
				y = Sea + 1
			} else if y < Sea+3 {
				y = Sea + 3
			}
			y += (n % 3) - 1
			v := Village{X: x, Y: y, Z: z, Biome: bio, Layout: crossroadGen}
			putFixtures(w, v, i, n%3, 0)
		}
	}

	// Regression coordinates are independently checked by Go's built-in
	// TestDryV14RoadEntrancesArePassable. Exercise each repaired approach
	// with no veto, an occupied legacy veto, and frozen neighbouring terrain.
	known := []struct {
		seed       uint32
		x, z, side int
	}{
		{2, -1481, 1353, 0}, {3, 1471, -1214, 1}, {5, 825, -574, 1},
		{6, -1734, 1480, 1}, {12, 685, 75, 0}, {27, 584, -1329, 0},
		{37, 1348, 1227, 1}, {46, -71, 1332, 0}, {76, 215, 1852, 1},
	}
	kits := map[string]int{"meadow": 0, "forest": 1, "desert": 2, "acacia": 3, "birch": 4, "cherry": 5, "snow": 6, "ocean": 7}
	for _, f := range known {
		for mode := 0; mode < 3; mode++ {
			w := loadWorld("")
			w.Seed = f.seed
			v, ok := w.villageCellAt(floorDiv(f.x, 128), floorDiv(f.z, 128))
			if !ok || v.X != f.x || v.Z != f.z {
				t.Fatalf("missing known ramp %+v", f)
			}
			if _, ok := w.dryCrossroadGrade(v, villagePlanAt(v).turn, f.side); !ok {
				t.Fatalf("missing impassable approach %+v", f)
			}
			putFixtures(w, v, kits[v.Biome], mode, f.side)
		}
	}

	if err = out.Flush(); err != nil {
		t.Fatal(err)
	}
	if err = f.Close(); err != nil {
		t.Fatal(err)
	}
	t.Logf("%d crossroad ramp chunk fixtures, %d changed, %d repaired approaches", rows, changed, repair)
}
