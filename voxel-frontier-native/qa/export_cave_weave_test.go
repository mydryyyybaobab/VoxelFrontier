package main

import (
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

func bwProtect(w *World, a caveWeaveSample) bool {
	const length = 24
	if w.frozenArea(a.x, a.z, length+4) {
		return true
	}
	for _, v := range w.villagesAround(a.x, a.z) {
		if abs(v.X-a.x) <= length+40 && abs(v.Z-a.z) <= length+40 {
			return true
		}
	}
	for _, v := range w.campsAround(a.x, a.z) {
		if abs(v.X-a.x) <= length+17 && abs(v.Z-a.z) <= length+17 {
			return true
		}
	}
	for _, v := range w.surveyStationsAround(a.x, a.z) {
		if abs(v.X-a.x) <= length+24 && abs(v.Z-a.z) <= length+24 {
			return true
		}
	}
	return false
}
func bwBytes(in []byte) uint64 { h := fnv.New64a(); h.Write(in); return h.Sum64() }
func bwColumnsHash(cs [CS][CS]caveWeaveColumn) uint64 {
	h := fnv.New64a()
	for _, row := range cs {
		for _, p := range row {
			if p.active {
				h.Write([]byte{1, byte(p.floor), byte(p.ceiling), byte(p.rank + 2)})
			} else {
				h.Write([]byte{0, 0, 0, 0})
			}
		}
	}
	return h.Sum64()
}
func TestExportWeaveParity(t *testing.T) {
	f, e := os.Create("../qa/cave-weave-browser-fixtures.txt")
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	count, active, mouth, frozen := 0, 0, 0, 0
	for _, seed := range []uint32{0, 1, 42, 184763, 918273, 424242, 4294967295} {
		for variant := 0; variant < 2; variant++ {
			w := loadWorld("")
			w.Seed = seed
			if variant == 1 {
				for _, c := range [][2]int{{0, 0}, {1, -1}, {-5, 2}, {7, -2}, {127, 127}} {
					w.frozen[ChunkKey{c[0], c[1]}] = &Chunk{}
				}
			}
			chunks := map[[2]int]bool{}
			add := func(cx, cz int) {
				k := [2]int{cx, cz}
				if chunks[k] || !overworldChunk(cx, cz) {
					return
				}
				chunks[k] = true
				x0, z0 := cx*CS, cz*CS
				mask, bit := uint(0), uint(1)
				for z := floorDiv(z0-30, caveWeaveCell); z <= floorDiv(z0+CS+29, caveWeaveCell); z++ {
					for x := floorDiv(x0-30, caveWeaveCell); x <= floorDiv(x0+CS+29, caveWeaveCell); x++ {
						if bwProtect(w, w.weaveAnchor(x, z)) {
							mask |= bit
						}
						bit <<= 1
					}
				}
				cols, any := w.weaveColumns(cx, cz)
				b := bwBase(w, cx, cz)
				before := bwBytes(b.Data[:])
				w.carveCaveWeave(b, cx, cz)
				hasMouth := false
				for _, row := range cols {
					for _, p := range row {
						if p.active && p.ceiling == Height-1 {
							hasMouth = true
							break
						}
					}
				}
				if any {
					active++
				}
				if hasMouth {
					mouth++
				}
				if variant == 1 && w.frozen[ChunkKey{cx, cz}] != nil {
					frozen++
				}
				fmt.Fprintf(f, "%d %d %d %d %x %t %016x %016x %016x\n", seed, w.Gen, cx, cz, mask, any, before, bwColumnsHash(cols), bwBytes(b.Data[:]))
				count++
			}
			for cz := -9; cz <= 8; cz++ {
				for cx := -7; cx <= 6; cx++ {
					if (cx+9+2*(cz+9))%3 == 0 {
						add(cx, cz)
					}
				}
			}
			for _, cx := range []int{-128, -127, 126, 127} {
				for _, cz := range []int{-128, -127, 0, 126, 127} {
					add(cx, cz)
				}
			}
			for cz := -9; cz <= 9; cz++ {
				for cx := -9; cx <= 9; cx++ {
					a := w.weaveAnchor(cx, cz)
					m := w.weaveMouth(a, hash(cx, 823, cz, w.Seed))
					if len(m) == 0 {
						continue
					}
					for _, s := range m {
						add(floorDiv(s.x, CS), floorDiv(s.z, CS))
					}
				}
			}
		}
	}
	t.Logf("%d chunks; %d active, %d skylight, %d frozen coordinates", count, active, mouth, frozen)
	if count < 1000 || active < 700 || mouth < 5 || frozen < 10 {
		t.Fatal("insufficient coverage")
	}
}

func bwBase(w *World, cx, cz int) *Chunk {
	if w.depthsChunk(cx, cz) {
		return w.generateDepths(cx, cz)
	}
	c := &Chunk{}
	ores := w.oreDeposits(cx, cz)
	for lz := 0; lz < CS; lz++ {
		for lx := 0; lx < CS; lx++ {
			x, z := cx*CS+lx, cz*CS+lz
			h := w.terrain(x, z)
			bio := "meadow"
			if w.Gen >= 2 {
				bio = w.climate(x, z)
			}
			for y := 0; y <= h; y++ {
				b := Stone
				switch {
				case y == 0:
					b = Stone
				case w.Gen < 2 && h <= 15 && y >= h-3:
					b = Sand
				case w.Gen >= 2 && (h <= Sea+1 || bio == "desert") && y >= h-4:
					b = Sand
				case y == h && bio == "snow":
					b = Snow
				case y == h:
					b = Grass
				case y >= h-3:
					b = Dirt
				}
				if y > 1 && y < h-4 {
					if noise3(float64(x)/12, float64(y)/8, float64(z)/12, w.Seed+29) > .57 {
						continue
					}
					if ore, ok := ores[Pos{x, y, z}]; ok {
						b = ore
					}
				}
				c.Data[offset(lx, y, lz)] = b
			}
			if w.Gen >= 2 {
				for y := h + 1; y <= Sea; y++ {
					c.Data[offset(lx, y, lz)] = Water
				}
			}
			if w.Gen >= 2 && bio == "desert" && h > Sea+1 && hash(x, 73, z, w.Seed)%1000 < 3 {
				c.Data[offset(lx, h+1, lz)] = Cactus
				if h+2 < Height {
					c.Data[offset(lx, h+2, lz)] = Cactus
				}
			}
		}
	}
	// Evaluate trees beyond chunk edges so trunks and crowns meet seamlessly.
	for z := cz*CS - 3; z < cz*CS+CS+3; z++ {
		for x := cx*CS - 3; x < cx*CS+CS+3; x++ {
			if !w.tree(x, z) {
				continue
			}
			put := func(a, y, b int, id byte) {
				if floorDiv(a, CS) != cx || floorDiv(b, CS) != cz || y >= Height {
					return
				}
				i := offset(local(a), y, local(b))
				if c.Data[i] == Air || woodBlock(id) && foliage(c.Data[i]) {
					c.Data[i] = id
				}
			}
			w.treeShape(x, z, put)
		}
	}
	return c
}
