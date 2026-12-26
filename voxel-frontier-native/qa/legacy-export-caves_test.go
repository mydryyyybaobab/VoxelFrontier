package main

import (
	"fmt"
	"os"
	"testing"
)

func lcFixtureProtected(w *World, x, z int) bool {
	if w.frozenArea(x, z, caveRadius) {
		return true
	}
	for _, v := range w.villagesAround(x, z) {
		if abs(v.X-x) <= caveRadius+37 && abs(v.Z-z) <= caveRadius+37 {
			return true
		}
	}
	for _, v := range w.surveyStationsAround(x, z) {
		if abs(v.X-x) <= caveRadius+21 && abs(v.Z-z) <= caveRadius+21 {
			return true
		}
	}
	for _, v := range w.campsAround(x, z) {
		if abs(v.X-x) <= caveRadius+14 && abs(v.Z-z) <= caveRadius+14 {
			return true
		}
	}
	return false
}
func TestExportExpandedCaveParity(t *testing.T) {
	f, err := os.Create(os.Getenv("VF_EXPANDED_FIXTURES"))
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	total, changed, mouths, vetoes, both := 0, 0, 0, 0, 0
	for _, seed := range []uint32{0, 1, 42, 184763, 918273, 424242, 4294967295} {
		for layout := 0; layout <= 3; layout++ {
			w := loadWorld("")
			w.Seed = seed
			if layout == 3 {
				w.Gen = currentGeneration - 1
			}
			w.loadCaveLayout(DiskWorld{Gen: w.Gen, CaveLayout: [...]int{caveLegacyLayout, caveExpandedLayout, caveWovenLayout, caveExpandedLayout}[layout]})
			if layout == 2 {
				for _, k := range []ChunkKey{{0, 0}, {1, -1}, {-27, 12}, {30, 28}, {127, 127}} {
					w.frozen[k] = &Chunk{}
				}
			}
			seen := map[ChunkKey]bool{}
			add := func(cx, cz int) {
				key := ChunkKey{cx, cz}
				if seen[key] || !overworldChunk(cx, cz) {
					return
				}
				seen[key] = true
				x0, z0 := cx*CS, cz*CS
				var mask uint32
				bit := uint32(1)
				for j := floorDiv(z0-caveRadius, caveCellSize); j <= floorDiv(z0+CS-1+caveRadius, caveCellSize); j++ {
					for i := floorDiv(x0-caveRadius, caveCellSize); i <= floorDiv(x0+CS-1+caveRadius, caveCellSize); i++ {
						for a := 0; a < 3; a++ {
							h := hash(i, 87+a*149, j, seed+733)
							x, z := i*caveCellSize+48+int(h>>7&15), j*caveCellSize+48+int(h>>17&15)
							if lcFixtureProtected(w, x, z) {
								mask |= bit
								vetoes++
							}
							bit <<= 1
						}
					}
				}
				var woven uint32
				bit = 1
				if w.wovenCaves {
					for z := floorDiv(z0-30, caveWeaveCell); z <= floorDiv(z0+CS+29, caveWeaveCell); z++ {
						for x := floorDiv(x0-30, caveWeaveCell); x <= floorDiv(x0+CS+29, caveWeaveCell); x++ {
							if bwProtect(w, w.weaveAnchor(x, z)) {
								woven |= bit
							}
							bit <<= 1
						}
					}
				}
				b := bwBase(w, cx, cz)
				base := bwBytes(b.Data[:])
				if w.wovenCaves {
					w.carveCaveWeave(b, cx, cz)
				}
				before := bwBytes(b.Data[:])
				w.buildCaves(b, cx, cz)
				after := bwBytes(b.Data[:])
				if after != before {
					changed++
					if before != base {
						both++
					}
				}
				fmt.Fprintf(f, "%d %d %d %d %d %x %x %016x %016x %016x\n", seed, w.Gen, cx, cz, layout, mask, woven, base, before, after)
				total++
			}
			for cz := -10; cz <= 10; cz += 2 {
				for cx := -10; cx <= 10; cx += 2 {
					add(cx, cz)
				}
			}
			for _, cx := range []int{-128, -127, 126, 127} {
				for _, cz := range []int{-128, -127, 0, 126, 127} {
					add(cx, cz)
				}
			}
			if layout == 1 || layout == 2 {
				sites := 0
				for j := -8; j <= 8; j++ {
					for i := -8; i <= 8; i++ {
						s, ok := w.caveCellAt(i, j)
						if !ok {
							continue
						}
						p := s.mouth()
						add(floorDiv(p.X, CS), floorDiv(p.Z, CS))
						mouths++
						sites++
						for z := floorDiv(s.Z-28, CS); z <= floorDiv(s.Z+28, CS); z++ {
							for x := floorDiv(s.X-28, CS); x <= floorDiv(s.X+28, CS); x++ {
								add(x, z)
							}
						}
						// Spread coverage over seeds/rotations without producing huge files.
						if sites == 4 {
							break
						}
					}
					if sites == 4 {
						break
					}
				}
			}
		}
	}
	t.Logf("%d chunks, %d changed by galleries, %d actual two-pass, %d mouths, %d vetoes", total, changed, both, mouths, vetoes)
	if changed < 300 || both < 25 || mouths < 16 || vetoes < 25 {
		t.Fatal("insufficient stage coverage")
	}
}
