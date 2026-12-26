package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"io"
	"os"
	"testing"
)

var svFixturesLegacy = []Village{
	{X: -160, Y: 25, Z: 0, Biome: "meadow", Legacy: true, Layout: 6},
	{X: 159, Y: 24, Z: -159, Biome: "forest", Legacy: true, Layout: 5},
	{X: 208, Y: 25, Z: -160, Biome: "snow", Legacy: true, Layout: 6},
	{X: -1029, Y: 26, Z: 773, Biome: "cherry", Legacy: true, Layout: 5},
	{X: 1534, Y: 23, Z: -1538, Biome: "desert", Legacy: true, Layout: 6},
}

func svFixtureState(w *World, mode int) {
	if mode == 0 {
		return
	}
	for j := -129; j <= 129; j++ {
		for i := -129; i <= 129; i++ {
			if hash(i, 18, j, w.Seed+773)%163 == 0 {
				w.frozen[ChunkKey{i, j}] = &Chunk{}
			}
		}
	}
	w.harborVeto = map[ChunkKey]bool{}
	w.preservedExpedition = map[ChunkKey]int{}
	w.v7VillageCells = map[ChunkKey]bool{}
	w.v8VillageCells = map[ChunkKey]bool{}
	w.v9VillageCells = map[ChunkKey]bool{}
	w.v10VillageCells = map[ChunkKey]bool{}
	w.v11VillageCells = map[ChunkKey]bool{}
	bits := []map[ChunkKey]bool{w.v7VillageCells, w.v8VillageCells, w.v9VillageCells, w.v10VillageCells, w.v11VillageCells}
	for j := -23; j <= 23; j++ {
		for i := -23; i <= 23; i++ {
			h := hash(i, 19, j, w.Seed+773)
			k := ChunkKey{i, j}
			if h%5 == 0 {
				w.harborVeto[k] = true
			}
			if (h>>5)%4 == 0 {
				w.preservedExpedition[k] = 12 + int((h>>8)%2)
			}
			for n, m := range bits {
				if (h>>uint(10+4*n))%9 == 0 {
					m[k] = true
				}
			}
		}
	}
	w.legacyVillages = append([]Village(nil), svFixturesLegacy...)
}
func svFixtureRecord(w io.Writer, v Village) {
	bio := map[string]int{"meadow": 1, "forest": 2, "desert": 3, "acacia": 4, "birch": 5, "cherry": 6, "snow": 7, "ocean": 8}
	fmt.Fprintf(w, "%d,%d,%d,%d,%t,%d;", v.X, v.Y, v.Z, bio[v.Biome], v.Legacy, v.Layout)
}

func TestExportStructureVillageParity(t *testing.T) {
	path := os.Getenv("VF_VILLAGE_FIXTURES")
	if path == "" {
		t.Skip("set VF_VILLAGE_FIXTURES to an output path")
	}
	f, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	out := bufio.NewWriter(f)
	total := 0
	for _, seed := range []uint32{0, 1, 42, 12345, 918273, 424242, 195008, 4294967295} {
		for _, gen := range []int{3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14} {
			for mode := 0; mode < 2; mode++ {
				w := loadWorld("")
				w.Seed, w.Gen = seed, gen
				svFixtureState(w, mode)
				for j := -23; j <= 23; j++ {
					digest := fnv.New64a()
					land, ocean, legacy, layout, camp := 0, 0, 0, 0, 0
					for i := -23; i <= 23; i++ {
						if v, ok := w.villageCellAt(i, j); ok {
							svFixtureRecord(digest, v)
							if v.Biome == "ocean" {
								ocean++
							} else {
								land++
							}
							if v.Layout != gen {
								layout++
							}
						} else {
							fmt.Fprint(digest, "-;")
						}
						x, z := i*w.villageGrid()+(j%2)*19, j*w.villageGrid()+(i%3)*27
						if i == 0 && j == 0 {
							x, z = 0, 0
						}
						for _, v := range w.villagesAround(x, z) {
							svFixtureRecord(digest, v)
							if v.Legacy {
								legacy++
							}
						}
						fmt.Fprint(digest, "|")
						for _, c := range w.campsAround(x, z) {
							fmt.Fprintf(digest, "%d,%d,%d,%d;", c.X, c.Y, c.Z, c.Variant)
							camp++
						}
						fmt.Fprint(digest, "/")
					}
					fmt.Fprintf(out, "%d %d %d %d %d %d %d %d %d %016x\n", seed, gen, mode, j, land, ocean, legacy, layout, camp, digest.Sum64())
					total++
				}
			}
		}
	}
	if err = out.Flush(); err != nil {
		t.Fatal(err)
	}
	if err = f.Close(); err != nil {
		t.Fatal(err)
	}
	t.Logf("%d village and composed camp fixture rows (47 cells and neighborhoods each)", total)
}
