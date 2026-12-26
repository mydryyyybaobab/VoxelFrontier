package main

import (
	"bufio"
	"fmt"
	"os"
	"testing"
)

func TestExportStructureRuntimeResidents(t *testing.T) {
	path := os.Getenv("VF_RESIDENT_FIXTURES")
	if path == "" {
		t.Skip("set VF_RESIDENT_FIXTURES")
	}
	file, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	out := bufio.NewWriter(file)
	roles := map[string]int{"Фермер": 8, "Рыбак": 10, "Плотник": 11, "Каменщик": 12}
	cover := map[string]int{}
	rows := 0
	for _, seed := range []uint32{0, 1, 2, 42, 76, 184763, 918273, 4294967295} {
		w := loadWorld("")
		w.Seed = seed
		for j := -16; j < 16; j++ {
			for i := -16; i < 16; i++ {
				v, ok := w.villageCellAt(i, j)
				if !ok || cover[v.Biome] >= 2 {
					continue
				}
				cover[v.Biome]++
				g := newGame(w)
				p := &Player{Pos: Vec{float64(v.X) + .5, float64(v.Y+1) + .01, float64(v.Z) + 2.5}}
				fmt.Fprintf(out, "V %d %d %d %d %s\n", seed, v.X, v.Y, v.Z, v.Biome)
				for i := 0; i < 2; i++ {
					pro := professionFor(v, i)
					fmt.Fprintf(out, "O %d %d %d\n", i, roles[pro.label], len(pro.offers))
					for _, a := range pro.offers {
						fmt.Fprintf(out, "I %s %s %d %s %d\n", a.ID, a.Cost, a.N, a.Reward, a.Count)
					}
				}
				for tick := 1; tick <= 100; tick++ {
					g.tickWalkers([]*Player{p}, .05)
					if tick == 1 || tick%10 == 0 {
						for a := 0; a < 2; a++ {
							w := g.Walkers[Pos{v.X + a, v.Y, v.Z}.String()]
							if w == nil {
								t.Fatalf("no resident at %+v", v)
							}
							fmt.Fprintf(out, "W %d %d %.17g %.17g %.17g %.17g\n", tick, a, w.Pos.X, w.Pos.Y, w.Pos.Z, w.Yaw)
							rows++
						}
					}
				}
			}
		}
	}
	if e := out.Flush(); e != nil {
		t.Fatal(e)
	}
	if e := file.Close(); e != nil {
		t.Fatal(e)
	}
	t.Logf("%+v: %d Go resident trajectory samples", cover, rows)
}
