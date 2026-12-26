package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

// Compile only in a copy of the Go authority, as structure_camps_export_test.go.
func TestExportStructureCampParity(t *testing.T) {
	path := os.Getenv("VF_CAMP_FIXTURES")
	if path == "" {
		t.Skip("set VF_CAMP_FIXTURES to an output path")
	}
	f, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	out := bufio.NewWriter(f)
	rows, changed := 0, 0
	for _, seed := range []uint32{0, 1, 42, 12345, 918273, 424242, 195008, 4294967295} {
		for _, gen := range []int{6, 7, 10, 14} {
			for mode := 0; mode < 2; mode++ {
				w := loadWorld("")
				w.Seed, w.Gen = seed, gen
				// Pick naturally accepted camps first, then freeze or register a legacy
				// village on some of them to exercise both vetoes independently.
				selected := []Camp{}
				for j := -20; j <= 19; j++ {
					for i := -20; i <= 19; i++ {
						if c, ok := w.computeCamp(i, j); ok {
							selected = append(selected, c)
						}
					}
				}
				if mode == 1 {
					for i, c := range selected {
						if i%4 == 0 {
							w.frozen[ChunkKey{floorDiv(c.X, CS), floorDiv(c.Z, CS)}] = &Chunk{}
						} else if i%4 == 1 {
							w.legacyVillages = append(w.legacyVillages, Village{X: c.X + 48, Y: c.Y, Z: c.Z, Legacy: true})
						}
					}
					w.campCache, w.villageCache = nil, nil
				}
				chunks := map[ChunkKey]bool{}
				put := func(cx, cz int) {
					k := ChunkKey{cx, cz}
					if chunks[k] || cx < -Limit/CS || cx >= Limit/CS || cz < -Limit/CS || cz >= Limit/CS {
						return
					}
					chunks[k] = true
					x, z := cx*CS+8, cz*CS+8
					ax, az := floorDiv(x, campCell)-1, floorDiv(z, campCell)-1
					freeze, veto, bit := uint(0), uint(0), uint(1)
					for j := az; j < az+3; j++ {
						for i := ax; i < ax+3; i++ {
							h := hash(i, 267, j, seed+604)
							sx, sz := i*campCell+25+int((h>>8)%54), j*campCell+25+int((h>>16)%54)
							if w.frozenArea(sx, sz, 14) {
								freeze |= bit
							}
							for _, v := range w.villagesAround(sx, sz) {
								if abs(v.X-sx) < 49 && abs(v.Z-sz) < 49 {
									veto |= bit
									break
								}
							}
							bit <<= 1
						}
					}
					candidates := w.campsAround(x, z)
					signature := fnv.New64a()
					near := false
					for _, c := range candidates {
						fmt.Fprintf(signature, "%d,%d,%d,%d;", c.X, c.Y, c.Z, c.Variant)
						if abs(c.X-x) <= 41 && abs(c.Z-z) <= 41 {
							near = true
						}
					}
					b := &Chunk{}
					for i := range b.Data {
						b.Data[i] = byte((i*31 + i/71*7 + 101) % 74)
					}
					before := *b
					w.buildCamps(b, cx, cz)
					if before != *b {
						changed++
					}
					blocks := fnv.New64a()
					blocks.Write(b.Data[:])
					fmt.Fprintf(out, "%d %d %d %d %x %x %d %t %016x %016x\n", seed, gen, cx, cz, freeze, veto, len(candidates), near, signature.Sum64(), blocks.Sum64())
					rows++
				}
				for i, c := range selected {
					// Sample natural camps spread throughout the world, both variants.
					if i%13 != int(seed%13) {
						continue
					}
					a, b := floorDiv(c.X, CS), floorDiv(c.Z, CS)
					for dz := -1; dz <= 1; dz++ {
						for dx := -1; dx <= 1; dx++ {
							put(a+dx, b+dz)
						}
					}
				}
				for _, p := range [][2]int{{0, 0}, {-128, -128}, {127, 127}, {-128, 127}, {127, -128}, {-12, 39}, {36, -8}} {
					put(p[0], p[1])
				}
			}
		}
	}
	if err := out.Flush(); err != nil {
		t.Fatal(err)
	}
	if err := f.Close(); err != nil {
		t.Fatal(err)
	}
	t.Logf("%d camp-overlay fixtures, %d modified chunks", rows, changed)
}
