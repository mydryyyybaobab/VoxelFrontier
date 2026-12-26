package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestExportNativeImportStage(t *testing.T) {
	dir := os.Getenv("VF_STAGE_QA")
	if dir == "" {
		t.Fatal("VF_STAGE_QA required")
	}
	w := loadWorld("")
	w.Seed = 42
	pos := Vec{100.5, 49.01, 100.5}
	p := &Player{Name: "Искра", Pos: pos, HP: 16.5, Food: 13.25, Oxygen: 18, BandageWait: 2.5, Survival: Survival{Version: 1, Wood: true, Deaths: 5},
		Depths: &DepthsProgress{Visited: true, FortressDiscovered: true, FortressCheckpoint: &Pos{4148, 30, 0}, Return: &pos, ReturnYaw: 0.5},
		Survey: &SurveyMark{50, 25, -70, "station"}, SurveyLog: []SurveyMark{{-15, 25, -41, "camp"}},
		FieldOrders: &fieldOrders{Rev: 37, ID: "garden", Origin: Pos{6, 0, 6}, Cells: []Pos{{106, 49, 100}, {106, 49, 100}}, Marks: 12, FirstSupply: 3}}
	p.Bag[0] = Stack{ID: "wood_pick", N: 1, Dur: 29}
	p.Bag[35] = Stack{ID: "torch", N: 12}
	c := ChestState{Pos: Pos{104, 49, 100}}
	c.Bag[26] = Stack{ID: "coal", N: 32}
	kiln := SavedKiln{Pos: Pos{105, 49, 100}, Kiln: Kiln{Input: Stack{ID: "iron_ore", N: 6}, Fuel: Stack{ID: "coal", N: 2}, Output: Stack{ID: "iron_ingot", N: 3}, Burn: 16.5, Progress: 2.5}}
	raw := DiskWorld{Seed: w.Seed, Gen: 14, SpruceSpecies: true, DepthsLayout: depthsLegacyLayout, CaveLayout: caveWovenLayout, SurveyRedesign: true, RampPatch: true,
		Edits: []Edit{{Pos{100, 48, 100}, Stone}, {Pos{100, 49, 100}, Air}, {Pos{100, 50, 100}, Air}, {Pos{100, 51, 100}, Air},
			{c.Pos, Chest}, {kiln.Pos, Furnace}, {Pos{106, 48, 100}, Dirt}, {Pos{106, 49, 100}, YoungWheat}}}
	fixture := DiskGame{World: raw, Time: 322.25, Players: map[string]*Player{"synthetic-only": p}, Chests: []ChestState{c}, Kilns: []SavedKiln{kiln},
		Crops: []CropState{{Pos: Pos{106, 49, 100}, Remaining: 34.5}}, Drops: []*Drop{{ID: "synthetic-drop", Item: "cobble", N: 7, Age: 21.25, VY: -0.5, Pos: Vec{101.5, 50, 100.5}}}}
	out, err := json.Marshal(fixture)
	if err != nil {
		t.Fatal(err)
	}
	if err = os.WriteFile(filepath.Join(dir, "stage.json"), out, 0600); err != nil {
		t.Fatal(err)
	}
}
