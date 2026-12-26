package main

import (
	"fmt"
	"os"
	"testing"
)

func markType(k string) int {
	switch k {
	case "village":
		return 1
	case "station":
		return 2
	case "camp":
		return 3
	}
	return 0
}
func landmarkType(s string) int {
	switch s {
	case "Деревня":
		return 1
	case surveyStationName:
		return 2
	case "Покинутый лагерь":
		return 3
	}
	return 0
}

func TestExportNewLandmarkParity(t *testing.T) {
	f, e := os.Create(os.Getenv("VF_LANDMARK_FIXTURE"))
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	for _, seed := range []uint32{0, 1, 42, 184763, ^uint32(0)} {
		w := loadWorld("")
		w.Seed = seed
		g := newGame(w)
		chest := func(q Pos, kind int) {
			fmt.Fprintf(f, "C %d %d %d %d %d", seed, q.X, q.Y, q.Z, kind)
			for _, stack := range g.generatedChest(q)[:27] {
				id := stack.ID
				if id == "" {
					id = "-"
				}
				fmt.Fprintf(f, " %s %d %d", id, stack.N, stack.Dur)
			}
			fmt.Fprintln(f)
		}
		test := func(x, z int) {
			p := Vec{float64(x) + .25, 32, float64(z) + .75}
			candidates := w.surveyTargets(p)
			fmt.Fprintf(f, "P %d %d %d %d", seed, x, z, landmarkType(w.landmarkAt(x, z)))
			var visited []SurveyMark
			for i := 0; i < 3; i++ {
				mark := nearestSurvey(p, candidates, visited)
				if mark == nil {
					fmt.Fprint(f, " 0 0 0 0")
					continue
				}
				fmt.Fprintf(f, " %d %d %d %d", markType(mark.Kind), mark.X, mark.Y, mark.Z)
				visited = append(visited, *mark)
			}
			fmt.Fprintln(f)
		}
		for iz := -12; iz <= 12; iz++ {
			for ix := -12; ix <= 12; ix++ {
				if ((ix*ix + iz*iz) % 9) == 0 {
					test(ix*149, iz*149)
				}
				if v, ok := w.villageCellAt(ix, iz); ok {
					test(v.X+30, v.Z-30)
					chest(Pos{v.X, v.Y + 1, v.Z}, 0)
				}
				if s, ok := w.surveyStationCellAt(ix, iz); ok {
					test(s.X, s.Z)
					chest(s.chest(), 2)
				}
				if c, ok := w.campCellAt(ix, iz); ok {
					test(c.X, c.Z+15)
					chest(c.chestPos(), 3)
				}
			}
		}
	}
}
