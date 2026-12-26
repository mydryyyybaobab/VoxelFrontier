package main

import (
	"fmt"
	"hash/fnv"
	"os"
	"sort"
	"testing"
)

func composeDigest(c *Chunk) uint64 {
	h := fnv.New64a()
	_, _ = h.Write(c.Data[:])
	return h.Sum64()
}

func TestExportComposedSurface(t *testing.T) {
	name := os.Getenv("VF_COMPOSE_FIXTURES")
	if name == "" {
		t.Skip("parity fixture exporter")
	}
	f, err := os.Create(name)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	unchanged, total, camps, stations, frozen, depths, villages := 0, 0, 0, 0, 0, 0, 0
	for k, seed := range []uint32{184763, 0, 0xffffffff, 128054, 4317, 7746641} {
		for mode := 0; mode < 3; mode++ {
			w := loadWorld("")
			w.Seed = seed
			w.wovenCaves = mode == 0
			w.cavesLegacy = mode == 2
			w.depthsLegacy = mode == 2
			w.spruceSpecies = (k+mode)%2 == 0
			w.legacyStations = map[ChunkKey]bool{}
			w.stationVeto = map[ChunkKey]bool{}
			for z := -19; z <= 19; z++ {
				for x := -19; x <= 19; x++ {
					q := ChunkKey{x, z}
					w.legacyStations[q] = hash(x, 287, z, seed)%5 == 0
					w.stationVeto[q] = hash(x, 401, z, seed)%11 == 0
				}
			}
			chunks := map[ChunkKey]bool{}
			for z := -128; z < 128; z++ {
				for x := -128; x < 128; x++ {
					if hash(x, 766, z, seed)%1801 == 0 {
						q := ChunkKey{x, z}
						c := &Chunk{}
						c.Data[500] = Cobble
						w.frozen[q] = c
						chunks[q] = true
					}
				}
			}
			for j := 0; j < 120; j++ {
				h := hash(j, 328+mode, k, seed)
				chunks[ChunkKey{int(h&255) - 128, int(h>>8&255) - 128}] = true
			}
			add := func(x, z int) {
				for a := -1; a <= 1; a++ {
					for b := -1; b <= 1; b++ {
						q := ChunkKey{floorDiv(x, CS) + a, floorDiv(z, CS) + b}
						if overworldChunk(q.X, q.Z) {
							chunks[q] = true
						}
					}
				}
			}
			for j := 0; j < 29; j++ {
				h := hash(j, 314, k, seed)
				x, z := int(h&31)-16, int(h>>8&31)-16
				if c, ok := w.campCellAt(x, z); ok {
					camps++
					add(c.X, c.Z)
				}
				if s, ok := w.surveyStationCellAt(x, z); ok {
					stations++
					add(s.X, s.Z)
				}
				if c, ok := w.caveCellAt(x, z); ok {
					add(c.X, c.Z)
				}
				if v, ok := w.villageCellAt(x, z); ok {
					villages++
					add(v.X, v.Z)
				}
			}
			for j := 0; j < 42; j++ {
				h := hash(j, 617+mode, k, seed)
				maxX, minZ, maxZ := w.depthsBounds()
				x := depthsMinX/CS + int(h&0xff)%((maxX-depthsMinX)/CS)
				z := minZ/CS + int(h>>8&0xff)%((maxZ-minZ)/CS)
				chunks[ChunkKey{x, z}] = true
			}
			ordered := make([]ChunkKey, 0, len(chunks))
			for q := range chunks {
				ordered = append(ordered, q)
			}
			sort.Slice(ordered, func(i, j int) bool { a, b := ordered[i], ordered[j]; return a.Z < b.Z || a.Z == b.Z && a.X < b.X })
			for _, q := range ordered {
				if w.depthsChunk(q.X, q.Z) {
					depths++
				}
				w.record(Pos{q.X*CS + 3, 63, q.Z*CS + 5}, Glass)
				w.record(Pos{q.X*CS + 1, 2, q.Z*CS + 2}, Air)
				w.record(Pos{q.X*CS + 11, 30, q.Z*CS + 9}, Torch)
				var want, final uint64
				if c := w.frozen[q]; c != nil {
					frozen++
					want = composeDigest(c)
					final = want
				} else {
					want = composeDigest(w.qaGenerateWithoutVillageGeometry(q.X, q.Z))
					final = composeDigest(w.generate(q.X, q.Z))
				}
				total++
				if want == final {
					unchanged++
				}
				fmt.Fprintf(f, "%d %d %t %d %d %016x %016x\n", seed, mode, w.spruceSpecies, q.X, q.Z, want, final)
			}
		}
	}
	t.Logf("%d chunks (%d affected by village geometry; %d frozen; %d Depths), %d camp, %d station and %d village neighborhoods", total, total-unchanged, frozen, depths, camps, stations, villages)
}
