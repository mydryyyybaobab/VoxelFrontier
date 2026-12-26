package main

import (
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

func ldDigest(p []byte) uint64 { h := fnv.New64a(); h.Write(p); return h.Sum64() }
func TestExportDepthsParity(t *testing.T) {
	geo, e := os.Create(os.Getenv("VF_DEPTHS_GEOMETRY"))
	if e != nil {
		t.Fatal(e)
	}
	defer geo.Close()
	fmt.Fprintln(geo, "/* Generated from Go Depths authors. Ordered cuboid writes, including air. */\n#ifndef VF_LEGACY_DEPTHS_GEOMETRY_H\n#define VF_LEGACY_DEPTHS_GEOMETRY_H")
	w := loadWorld("")
	for _, v := range []struct {
		name  string
		write func(placeBlock, func(int, int, int, int, int, int, byte))
	}{
		{"ld_shrine_ops", w.buildDepthsShrine}, {"ld_bridge_ops", w.buildDepthsOldBridge}, {"ld_fort_ops", w.buildDepthsFortress},
	} {
		fmt.Fprintf(geo, "static const LDRect %s[]={\n", v.name)
		fill := func(x, y, z, a, b, c int, id byte) {
			fmt.Fprintf(geo, " {%d,%d,%d,%d,%d,%d,%d},\n", x, y, z, a, b, c, id)
		}
		v.write(func(x, y, z int, id byte) { fill(x, y, z, x, y, z, id) }, fill)
		fmt.Fprintln(geo, "};")
	}
	fmt.Fprintln(geo, "#endif")
	f, e := os.Create(os.Getenv("VF_DEPTHS_FIXTURES"))
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	chunks, invalid, carved, old, melt, rot := 0, 0, 0, 0, 0, 0
	for _, seed := range []uint32{0, 1, 11, 42, 184763, 918273, 424242, 4294967295} {
		for _, legacy := range []bool{false, true} {
			w := loadWorld("")
			w.Seed = seed
			if legacy {
				w.setDepthsLayout(depthsLegacyLayout)
			}
			s := w.depthsFortress()
			if !legacy {
				rot |= 1 << s.Turn
			}
			maxX, minZ, maxZ := w.depthsBounds()
			fmt.Fprintf(f, "F %d %t %d %d %d\n", seed, legacy, s.DX, s.DZ, s.Turn)
			seen := map[ChunkKey]bool{}
			add := func(cx, cz int) {
				k := ChunkKey{cx, cz}
				if seen[k] {
					return
				}
				seen[k] = true
				if !w.depthsChunk(cx, cz) {
					invalid++
					fmt.Fprintf(f, "B %d %t %d %d false 0 0\n", seed, legacy, cx, cz)
					return
				}
				chunks++
				if legacy {
					old++
				}
				a, b := w.generateDepthsBaseQA(cx, cz), w.generateDepths(cx, cz)
				ha, hb := ldDigest(a.Data[:]), ldDigest(b.Data[:])
				if ha != hb {
					carved++
				}
				for _, id := range a.Data {
					if id == DepthsMelt {
						melt++
						break
					}
				}
				fmt.Fprintf(f, "B %d %t %d %d true %016x %016x\n", seed, legacy, cx, cz, ha, hb)
			}
			for z := minZ/CS - 1; z <= maxZ/CS; z++ {
				for x := depthsMinX/CS - 1; x <= maxX/CS; x++ {
					if legacy || x%7 == 0 && z%5 == 0 || x <= depthsMinX/CS || x >= maxX/CS-1 || z <= minZ/CS || z >= maxZ/CS-1 {
						add(x, z)
					}
				}
			}
			places := []Pos{depthsGate, depthsEntry, w.depthsLootPos(), w.depthsAltarPos(), w.depthsFortressEntry()}
			for _, p := range []Pos{{4116, 0, -13}, {4140, 0, 42}, {4216, 0, 35}, {4191, 0, -42}, {4148, 0, -15}, {4209, 0, 15}} {
				places = append(places, s.At(p))
			}
			for _, p := range places {
				for cz := floorDiv(p.Z-18, CS); cz <= floorDiv(p.Z+18, CS); cz++ {
					for cx := floorDiv(p.X-18, CS); cx <= floorDiv(p.X+18, CS); cx++ {
						add(cx, cz)
					}
				}
			}
		}
	}
	t.Logf("%d valid chunks (%d old), %d invalid, %d structure chunks, %d molten, rotations %x", chunks, old, invalid, carved, melt, rot)
	if chunks < 1000 || carved < 120 || melt < 150 || old < 400 || invalid < 150 || rot != 15 {
		t.Fatal("insufficient coverage")
	}
}
