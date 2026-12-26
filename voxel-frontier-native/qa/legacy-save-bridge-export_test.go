package main

import (
	"encoding/json"
	"fmt"
	"hash/fnv"
	"os"
	"path/filepath"
	"testing"
)

func TestExportSnapshotBridgeCParity(t *testing.T) {
	dir := os.Getenv("VF_BRIDGE_QA")
	if dir == "" {
		t.Fatal("VF_BRIDGE_QA required")
	}
	for _, run := range []struct {
		tag          string
		gen          int
		seed         uint32
		patch        bool
		legacyDepths bool
	}{
		{"marked", 14, 2, true, false}, {"upgrade14", 14, 3, false, true}, {"upgrade13", 13, 1, false, false},
		{"upgrade12", 12, 184763, false, false}, {"upgrade7", 7, 4294967295, false, false},
	} {
		ref := loadWorld("")
		ref.Seed = run.seed
		ref.Gen = run.gen
		gw := DiskWorld{Seed: run.seed, Gen: run.gen, SpruceSpecies: run.gen%2 == 0, CaveLayout: caveWovenLayout,
			SurveyRedesign: run.patch, RampPatch: run.patch}
		if run.legacyDepths {
			gw.DepthsLayout = 1
		} else {
			gw.DepthsLayout = 2
		}
		gw.Edits = []Edit{{Pos{-9, 29, -11}, Glass}, {Pos{-9, 29, -11}, Air}, {Pos{-8, 28, -11}, Torch},
			{Pos{-15, 25, -15}, Sand}, {Pos{32, 16, 80}, Glass}, {Pos{32, 16, 80}, Air}, {Pos{32, 16, 80}, byte(254)}, {Pos{-15, 25, -15}, byte(250)}, {Pos{-16, 0, -16}, Air}, {Pos{2048, 20, 9}, Cobble},
			{Pos{4096, 18, 7}, Cobble}, {Pos{4098, 3, 14}, Air}, {Pos{4112, 31, 0}, Cobble},
			{Pos{4200, 30, 0}, DepthsStone}, {Pos{4812, 32, 7}, Glass}, {Pos{4812, 32, 7}, Air}}
		d0, d1 := make([]byte, CS*Height*CS), make([]byte, CS*Height*CS)
		for i := range d0 {
			d0[i] = byte((i + 7) % 73)
			d1[i] = byte((i + 3) % 73)
		}
		gw.Frozen = []FrozenChunk{{-1, -1, d0}, {2, 5, d0}, {-1, -1, d1}, {256, 1, d0}, {303, 23, d1}, {128, 0, d0}}
		gw.LegacyVillages = []Village{{X: 20, Y: 25, Z: 30, Biome: "forest", Legacy: true, Layout: 5}}
		gw.SurveyVeto = []ChunkKey{{-2, 1}}
		gw.LegacyStations = []ChunkKey{{-2, 1}, {2, 1}}
		gw.ExpeditionVillages = []savedCrossroadCell{{ChunkKey{-3, -3}, 12}, {ChunkKey{-3, -3}, 13}, {ChunkKey{-3, -3}, 9}}
		gw.LegacyRamps = []crossroadRoadKey{{ChunkKey{1, 0}, 1}, {ChunkKey{3, 2}, 5}}
		gw.HarborVeto = []ChunkKey{{3, 2}}
		gw.V7VillageCells = []ChunkKey{{3, 2}}
		gw.V8VillageCells = []ChunkKey{{3, 2}}
		gw.V9VillageCells = []ChunkKey{{3, 2}}
		gw.V10VillageCells = []ChunkKey{{3, 2}}
		gw.V11VillageCells = []ChunkKey{{3, 2}}
		g := DiskGame{World: gw, Time: 230, Players: map[string]*Player{}, Chests: []ChestState{{Pos: Pos{8, 26, 39}}}}
		positions := []Pos{{-9, 29, -11}, {-8, 28, -11}, {4098, 3, 14}, {4812, 32, 7}, {32, 16, 80}}
		// Real legacy and freshwater sites, real repaired road occupants, and
		// legacy station marks far from any logged position.
		villages, stations, ramps := 0, 0, 0
		for z := -14; z <= 14; z++ {
			for x := -14; x <= 14; x++ {
				if v, ok := ref.villageCellAt(x, z); ok {
					if villages < 8 && v.Biome != "ocean" {
						v0 := Pos{v.X + 8, v.Y + 1, v.Z + 6}
						g.Chests = append(g.Chests, ChestState{Pos: v0})
						positions = append(positions, v0)
						villages++
					}
					if run.gen == 14 && v.Biome != "ocean" {
						turn := villagePlanAt(v).turn
						for side := 0; side < 2; side++ {
							if _, changed := ref.dryCrossroadGrade(v, turn, side); changed && ramps < 8 {
								sign, shift := roadShift(v, side)
								dx, dz := rotated(34*sign, shift, turn)
								q := Pos{v.X + dx, v.Y + 2, v.Z + dz}
								g.Chests = append(g.Chests, ChestState{Pos: q})
								positions = append(positions, q)
								if run.patch {
									g.World.LegacyRamps = append(g.World.LegacyRamps, roadKey(v, side))
								}
								ramps++
							}
						}
					}
				}
				if ss, ok := ref.surveyStationCellAt(x, z); ok && stations < 8 {
					q := ss.entrance()
					positions = append(positions, q)
					if stations%2 == 0 {
						g.Chests = append(g.Chests, ChestState{Pos: q})
					}
					if stations%2 == 1 {
						p := &Player{Name: "Метка", Pos: Vec{10.25, 40, 15.5}, HP: 20, Food: 20,
							Survey: &SurveyMark{ss.X, ss.Y, ss.Z, "station"}}
						g.Players[fmt.Sprintf("synthetic-%d", stations)] = p
					}
					if run.patch {
						g.World.LegacyStations = append(g.World.LegacyStations, ChunkKey{x, z})
					}
					stations++
				}
			}
		}
		if run.gen == 14 && ramps < 1 {
			t.Fatal("missing genuine road coverage", run.tag, ramps)
		}
		f := filepath.Join(dir, run.tag+".json")
		raw, err := json.Marshal(g)
		if err != nil {
			t.Fatal(err)
		}
		if err = os.WriteFile(f, raw, 0600); err != nil {
			t.Fatal(err)
		}
		world := loadGame(f).W
		expect, err := os.Create(filepath.Join(dir, run.tag+".txt"))
		if err != nil {
			t.Fatal(err)
		}
		fmt.Fprintf(expect, "G %d %d %t %t %t %t\n", world.Seed, world.Gen, world.spruceSpecies, world.cavesLegacy, world.wovenCaves, world.depthsLegacy)
		for z := -22; z <= 22; z++ {
			for x := -22; x <= 22; x++ {
				k := ChunkKey{x, z}
				m := 0
				for bit, a := range []map[ChunkKey]bool{world.v7VillageCells, world.v8VillageCells, world.v9VillageCells, world.v10VillageCells, world.v11VillageCells} {
					if a[k] {
						m |= 1 << (7 + bit)
					}
				}
				fmt.Fprintf(expect, "M %d %d %d %d %t %t %t %t %t\n", x, z, world.preservedExpedition[k], m, world.harborVeto[k],
					world.stationVeto[k], world.legacyStations[k] && !world.stationVeto[k],
					world.crossroadRoadVeto[crossroadRoadKey{k, 0}], world.crossroadRoadVeto[crossroadRoadKey{k, 1}])
			}
		}
		seen := map[ChunkKey]bool{}
		count := 0
		add := func(cx, cz int) {
			k := ChunkKey{cx, cz}
			if seen[k] {
				return
			}
			seen[k] = true
			if !world.validWorldChunk(cx, cz) {
				fmt.Fprintf(expect, "C %d %d 0 0\n", cx, cz)
				return
			}
			kind := 1
			if world.frozen[k] != nil {
				kind = 2
			}
			c := world.chunk(cx, cz)
			h := fnv.New64a()
			h.Write(c.Data[:])
			fmt.Fprintf(expect, "C %d %d %d %016x\n", cx, cz, kind, h.Sum64())
			count++
		}
		for _, p := range positions {
			for j := -1; j <= 1; j++ {
				for i := -1; i <= 1; i++ {
					add(floorDiv(p.X, CS)+i, floorDiv(p.Z, CS)+j)
				}
			}
		}
		for z := -11; z <= 11; z += 2 {
			for x := -11; x <= 11; x += 2 {
				add(x, z)
			}
		}
		for _, x := range []int{-129, -128, 127, 128, 255, 256, 257, 263, 264, 280, 303, 304} {
			for _, z := range []int{-25, -24, -4, 0, 1, 3, 4, 23, 24} {
				add(x, z)
			}
		}
		if err = expect.Close(); err != nil {
			t.Fatal(err)
		}
		t.Log(run.tag, count, "world chunks;", villages, "saved village areas;", stations, "survey candidates;", ramps, "authored grade repairs")
	}
}
