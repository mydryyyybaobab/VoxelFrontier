package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

const bhfSide = 15

type bhfAction struct {
	q Pos
	b int
}
type bhfFixture struct {
	name       string
	g          *Game
	x, z       int
	actions    []bhfAction
	exactDrops bool
}

func bhfDigest(w *World, x0, z0 int) uint64 {
	h := fnv.New64a()
	for z := z0; z < z0+bhfSide; z++ {
		for x := x0; x < x0+bhfSide; x++ {
			for y := 0; y < Height; y++ {
				p := Pos{x, y, z}
				_, changed := w.Edits[p]
				flag := byte(0)
				if changed {
					flag = 1
				}
				h.Write([]byte{w.block(x, y, z), flag})
			}
		}
	}
	return h.Sum64()
}

func bhfNatural(w *World, x, z int) ([]Pos, []Pos) {
	logs, leaves := []Pos{}, []Pos{}
	w.treeShape(x, z, func(x, y, z int, b byte) {
		if !validPos(Pos{x, y, z}) || w.block(x, y, z) != b {
			return
		}
		if woodBlock(b) {
			logs = append(logs, Pos{x, y, z})
		}
		if foliage(b) {
			leaves = append(leaves, Pos{x, y, z})
		}
	})
	return logs, leaves
}

func bhfOverlap(w *World, x, z int, leaves []Pos) (Pos, bool) {
	own := map[Pos]bool{}
	for _, p := range leaves {
		own[p] = true
	}
	for q := x - 6; q <= x+6; q++ {
		for r := z - 6; r <= z+6; r++ {
			if (q == x && r == z) || !w.tree(q, r) || !w.livingTrunk(q, r) {
				continue
			}
			var found Pos
			hit := false
			w.treeShape(q, r, func(a, y, b int, id byte) {
				p := Pos{a, y, b}
				if foliage(id) && own[p] {
					found, hit = p, true
				}
			})
			if hit {
				return found, true
			}
		}
	}
	return Pos{}, false
}

func bhfTree(t *testing.T, seed uint32, gen int, spruce, requireOverlap, replaceBottom bool) bhfFixture {
	t.Helper()
	w := loadWorld("")
	w.Seed, w.Gen, w.spruceSpecies = seed, gen, spruce
	woodland := gen >= 4 && requireOverlap
	for x := -384; x <= 384; x += 16 {
		for z := -384; z <= 384; z++ {
			if !w.tree(x, z) || (woodland && w.climate(x, z) != "snow") {
				continue
			}
			logs, leaves := bhfNatural(w, x, z)
			if len(logs) < 4 || len(leaves) < 12 {
				continue
			}
			// The candidate must really cross the chunk boundary, not merely touch it.
			cross := false
			for _, q := range leaves {
				if floorDiv(q.X, CS) != floorDiv(x, CS) || floorDiv(q.Z, CS) != floorDiv(z, CS) {
					cross = true
					break
				}
			}
			if !cross {
				continue
			}
			overlap, ok := bhfOverlap(w, x, z, leaves)
			if requireOverlap && !ok {
				continue
			}
			// Edited leaves survive even if they keep the exact species byte.
			keep := leaves[0]
			if keep == overlap {
				keep = leaves[1]
			}
			p := bhfFixture{fmt.Sprintf("tree-%d-%d-%t-%t", seed, gen, spruce, requireOverlap), newGame(w), x - 7, z - 7, nil, false}
			p.actions = append(p.actions, bhfAction{keep, int(w.block(keep.X, keep.Y, keep.Z))})
			if replaceBottom {
				// Player-placed wood matching the old ID is not an original support.
				p.actions = append(p.actions, bhfAction{logs[0], int(w.block(logs[0].X, logs[0].Y, logs[0].Z))})
			}
			for _, q := range logs[1:] {
				p.actions = append(p.actions, bhfAction{q, int(Air)})
			}
			if !replaceBottom {
				p.actions = append(p.actions, bhfAction{logs[0], int(Air)})
			}
			// Simulate in a separate world instance to verify every fixture exercises real leaf removal.
			dropped := 0
			for _, q := range leaves {
				if !foliage(w.block(q.X, q.Y, q.Z)) {
					t.Fatal("bad initial canopy")
				}
			}
			w2 := loadWorld("")
			w2.Seed, w2.Gen, w2.spruceSpecies = seed, gen, spruce
			g2 := newGame(w2)
			for _, a := range p.actions {
				g2.edit(a.q, byte(a.b))
			}
			for _, q := range leaves {
				if !foliage(w2.block(q.X, q.Y, q.Z)) {
					dropped++
				}
			}
			if dropped < 4 {
				continue
			}
			if requireOverlap && !foliage(w2.block(overlap.X, overlap.Y, overlap.Z)) {
				t.Fatal("overlap crown fixture wrongly removed supported leaf")
			}
			if !foliage(w2.block(keep.X, keep.Y, keep.Z)) {
				t.Fatal("fixture removed edited leaf")
			}
			return p
		}
	}
	t.Fatalf("no suitable cross-chunk tree seed %d gen %d", seed, gen)
	return bhfFixture{}
}

func bhfSupports() bhfFixture {
	w := loadWorld("")
	w.Seed = 42
	f := bhfFixture{"supports", newGame(w), -7, -7, nil, true}
	add := func(x, y, z int, b byte) { f.actions = append(f.actions, bhfAction{Pos{x, y, z}, int(b)}) }
	for i, b := range []byte{WheatCrop, CarrotCrop, PotatoCrop, YoungWheat, YoungCarrot, YoungPotato} {
		x := i - 3
		add(x, 48, -4, Dirt)
		add(x, 49, -4, b)
		// Track a planted crop in Go state (test pseudo-command -1).
		if b >= YoungWheat {
			f.actions = append(f.actions, bhfAction{Pos{x, 49, -4}, -1})
		}
		add(x, 48, -4, Grass) // switching to another soil supports crop
		add(x, 48, -4, Stone) // removes crop and returns one item, including mature crops
	}
	for i, state := range []int{slabLower, slabUpper, slabDouble, stairsPosX} {
		q := ShapeMat0ForHarvest(state)
		x := i - 2
		add(x, 48, -2, Stone)
		add(x, 49, -2, Torch)
		add(x, 48, -2, q)
		add(x, 48, 0, Stone)
		add(x, 49, 0, ExpeditionLantern)
		add(x, 48, 0, q)
		add(x, 48, 2, Stone)
		add(x, 49, 2, DoorOpenX)
		add(x, 50, 2, DoorTopOpenX)
		add(x, 48, 2, q)
	}
	// Matching halves clean up without two drops. Mismatched halves survive
	// direct edits, exactly as the game does.
	add(2, 48, 4, Stone)
	add(2, 49, 4, DoorZ)
	add(2, 50, 4, DoorTopZ)
	add(2, 50, 4, Air)
	add(3, 48, 4, Stone)
	add(3, 49, 4, DoorZ)
	add(3, 50, 4, DoorTopX)
	add(3, 49, 4, Air)
	add(4, 48, 4, Stone)
	add(4, 49, 4, DoorX)
	add(4, 50, 4, DoorTopX)
	add(4, 49, 4, DoorOpenX)
	add(4, 50, 4, DoorTopOpenX)
	add(4, 49, 4, Air)
	add(5, 64, 4, Torch)
	return f
}
func ShapeMat0ForHarvest(r int) byte { return shapeBlock(0, r) }

func TestExportBrowserHarvest(t *testing.T) {
	path := os.Getenv("VF_HARVEST_FIXTURES")
	if path == "" {
		t.Skip("set VF_HARVEST_FIXTURES")
	}
	file, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	out := bufio.NewWriter(file)
	actions := 0
	fixtures := []bhfFixture{bhfSupports()}
	for _, a := range []struct {
		seed                     uint32
		gen                      int
		spruce, overlap, replace bool
	}{
		{42, 14, true, true, false}, {1, 14, true, true, true}, {0, 14, false, true, false},
		{184763, 14, true, false, false}, {4294967295, 14, true, false, true},
		{42, 13, true, false, false}, {918273, 7, true, false, true}, {42, 4, false, false, false},
		{42, 3, false, false, true}, {42, 2, false, false, false}, {42, 1, false, false, true},
	} {
		fixtures = append(fixtures, bhfTree(t, a.seed, a.gen, a.spruce, a.overlap, a.replace))
	}
	for _, f := range fixtures {
		g := f.g
		w := g.W
		fmt.Fprintf(out, "F %s %d %d %t %d %d %t %d\n", f.name, w.Seed, w.Gen, w.spruceSpecies, f.x, f.z, f.exactDrops, len(f.actions))
		for z := f.z; z < f.z+bhfSide; z++ {
			for x := f.x; x < f.x+bhfSide; x++ {
				y := 0
				for y < Height {
					h := y
					b := w.block(x, y, z)
					for y < Height && w.block(x, y, z) == b {
						y++
					}
					fmt.Fprintf(out, "%d %d ", y-h, b)
				}
				fmt.Fprintln(out)
			}
		}
		for _, a := range f.actions {
			var ok bool
			before := len(g.Drops)
			if a.b < 0 {
				g.Crops[a.q] = 90
				ok = true
			} else {
				ok = g.edit(a.q, byte(a.b))
			}
			n := len(g.Drops) - before
			if !f.exactDrops {
				n = 0
			}
			fmt.Fprintf(out, "A %d %d %d %d %t %016x %d %d\n", a.q.X, a.q.Y, a.q.Z, a.b, ok, bhfDigest(w, f.x, f.z), len(g.Crops), n)
			if f.exactDrops {
				for _, d := range g.Drops[before:] {
					fmt.Fprintf(out, "D %s %d %.17g %.17g %.17g %.17g\n", d.Item, d.N, d.Pos.X, d.Pos.Y, d.Pos.Z, d.VY)
				}
			}
			actions++
		}
	}
	if e = out.Flush(); e != nil {
		t.Fatal(e)
	}
	if e = file.Close(); e != nil {
		t.Fatal(e)
	}
	t.Logf("%d harvest fixtures, %d authoritative transitions", len(fixtures), actions)
}
