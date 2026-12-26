package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestExportTerrainSaveParser(t *testing.T) {
	dir := os.Getenv("VF_SAVE_QA")
	if dir == "" {
		t.Fatal("VF_SAVE_QA required")
	}
	emit := func(name string, v any) {
		data, err := json.Marshal(v)
		if err != nil {
			t.Fatal(err)
		}
		if err = os.WriteFile(filepath.Join(dir, name+".json"), data, 0600); err != nil {
			t.Fatal(err)
		}
	}
	frozen := make([]byte, CS*Height*CS)
	for i := range frozen {
		frozen[i] = byte((i*31 + i/11) % 73)
	}
	w := DiskWorld{Seed: 4294967295, Gen: 14, SpruceSpecies: true, CaveLayout: caveWovenLayout, DepthsLayout: depthsExpanseLayout, SurveyRedesign: true, RampPatch: true,
		Edits: []Edit{{Pos{-37, 28, -100}, 0}, {Pos{4863, 8, 383}, CopperOre}, {Pos{-37, 28, -100}, MossyStone}}, Frozen: []FrozenChunk{{-8, 13, frozen}}}
	emit("raw", w)
	w.LegacyStations = []ChunkKey{{3, -2}}
	w.HarborVeto = []ChunkKey{{-5, 7}}
	emit("game", DiskGame{World: w, Time: 97.3, Players: map[string]*Player{"Игрок": nil}})
	w = DiskWorld{Seed: 0, Gen: 6, Edits: []Edit{{Pos{4096, 31, -64}, MossyStone}}, Frozen: []FrozenChunk{{256, -4, frozen}}}
	if w.chooseDepthsLayout(false) != 1 {
		t.Fatal("fixture should exercise legacy realm inference")
	}
	emit("legacy", w)
	w = DiskWorld{Seed: 11, Gen: 13, CaveLayout: caveWovenLayout}
	if w.chooseDepthsLayout(false) != 2 {
		t.Fatal("fixture should exercise empty legacy activity")
	}
	emit("empty", w)
}
