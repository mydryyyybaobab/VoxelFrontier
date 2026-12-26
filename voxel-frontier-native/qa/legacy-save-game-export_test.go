package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestExportGameCParity(t *testing.T) {
	dir := os.Getenv("VF_GAME_QA")
	if dir == "" {
		t.Fatal("VF_GAME_QA required")
	}
	emit := func(name string, g DiskGame, want int) {
		t.Helper()
		if got := g.World.chooseDepthsLayout(g.hasOldDepthsActivity()); got != want {
			t.Fatalf("%s got %d want %d", name, got, want)
		}
		data, err := json.Marshal(g)
		if err != nil {
			t.Fatal(err)
		}
		if err = os.WriteFile(filepath.Join(dir, name+".json"), data, 0600); err != nil {
			t.Fatal(err)
		}
	}
	g := DiskGame{World: DiskWorld{Seed: 4294967295, Gen: 14, CaveLayout: 3, SpruceSpecies: true}, Time: 342.375,
		Players: map[string]*Player{"omit-this-synthetic-account-key": nil}}
	emit("virgin", g, 2)
	p := &Player{Name: "Искра", Pos: Vec{-25.75, 25.125, -21.5}, HP: 16.5, Food: 13.25, Oxygen: 17.75, BandageWait: 0.125,
		Critical: true, PvP: true, Crouching: true, Survival: Survival{Version: 1, Wood: true, Fire: true, Iron: true, Deaths: 2},
		Survey: &SurveyMark{224, 29, -403, "station"}, SurveyLog: []SurveyMark{{5, 25, -17, "camp"}, {224, 29, -403, "station"}},
		FieldOrders: &fieldOrders{Rev: ^uint64(0), ID: "torches", Count: 2, Origin: Pos{0, 24, 4}, Cells: []Pos{{1, 31, 5}, {6, 15, 9}}, ClaimedDay: -1, Marks: 12, FirstSupply: 5}}
	p.Bag[0] = Stack{ID: "iron_pick", N: 1, Dur: 147}
	p.Bag[35] = Stack{ID: "torch", N: 9}
	g.Players["fake-profile-do-not-retain"] = p
	g.Chests = []ChestState{{Pos: Pos{-24, 25, -22}}}
	g.Chests[0].Bag[17] = Stack{ID: "fish", N: 3}
	g.Kilns = []SavedKiln{{Pos: Pos{-20, 26, -24}, Kiln: Kiln{Input: Stack{ID: "iron_ore", N: 6}, Fuel: Stack{ID: "coal", N: 2}, Output: Stack{ID: "iron_ingot", N: 3}, Burn: 1.125, Progress: 7.875}}}
	g.Crops = []CropState{{Pos: Pos{-18, 21, -19}, Remaining: 43.25}}
	g.Drops = []*Drop{nil, {ID: "synthetic-item", Item: "stone_pick", N: 1, Dur: 44, Pos: Vec{-21.25, 27.125, -17.5}, Age: 9.125, VY: -0.75}}
	emit("detailed", g, 2)
	p.Depths = &DepthsProgress{Return: &Vec{-22, 25, -24}, ReturnYaw: 1.25, FortressCheckpoint: &Pos{4192, 30, 0}}
	emit("history", g, 1)
	g.World.DepthsLayout = depthsExpanseLayout
	emit("pinned", g, 2)
	g.World.DepthsLayout = 0
	p.Depths = nil
	p.Pos.X = 4096
	p.Pos.Z = -64
	emit("player", g, 1)
	p.Pos.X = -25
	p.Pos.Z = -21
	g.Chests[0].X = 4200
	g.Chests[0].Z = 4
	emit("chest", g, 1)
	g.Chests[0].X = -24
	g.Chests[0].Z = -22
	g.Kilns[0].X = 4200
	g.Kilns[0].Z = -3
	emit("kiln", g, 1)
	g.Kilns[0].X = -20
	g.Kilns[0].Z = -24
	g.Crops[0].X = 4154
	g.Crops[0].Z = -61
	emit("crop", g, 1)
	g.Crops[0].X = -18
	g.Crops[0].Z = -19
	g.Drops[1].Pos.X = 4223.999
	g.Drops[1].Pos.Z = 63.999
	emit("drop", g, 1)
	g.Drops[1].Pos.X = 4224
	g.Drops[1].Pos.Z = 63.999
	emit("border", g, 2)
}
