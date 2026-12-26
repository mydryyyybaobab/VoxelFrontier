package main

import (
	"encoding/json"
	"fmt"
	"hash/fnv"
	"os"
	"path/filepath"
	"testing"
)

// This fixture uses the current Go writer and reloads every synthetic saved
// generation through production loadGame. It never locates a real world.
func TestExportV9GenerationMatrix(t *testing.T) {
	dir := os.Getenv("VF_GENERATION_FIXTURES")
	if dir == "" {
		t.Fatal("VF_GENERATION_FIXTURES required")
	}
	put := func(name string, d DiskGame) {
		t.Helper()
		raw, e := json.Marshal(d)
		if e != nil {
			t.Fatal(e)
		}
		if e = os.WriteFile(filepath.Join(dir, name+".json"), raw, 0600); e != nil {
			t.Fatal(e)
		}
	}
	for gen := 7; gen <= 14; gen++ {
		w := loadWorld("")
		w.Seed = uint32(51 + gen)
		d := DiskGame{World: DiskWorld{Seed: w.Seed, Gen: gen, SpruceSpecies: gen%2 == 0,
			CaveLayout: caveWovenLayout, DepthsLayout: depthsExpanseLayout, SurveyRedesign: gen == 14, RampPatch: gen == 14},
			Time: 348.5, Players: map[string]*Player{}}
		if gen%2 == 0 {
			d.World.DepthsLayout = depthsLegacyLayout
		}
		p := &Player{Name: "Пример", HP: 18, Food: 11, Oxygen: 20, Pos: Vec{104.5, 49.01, 104.5}}
		p.Bag[13] = Stack{ID: "iron_pick", N: 1, Dur: 210}
		d.Players["synth-player-not-retained"] = p
		d.World.Edits = []Edit{
			{Pos{104, 48, 104}, Stone}, {Pos{104, 49, 104}, Air}, {Pos{104, 50, 104}, Air}, {Pos{104, 51, 104}, Air},
			{Pos{105, 49, 104}, Stone}, {Pos{105, 49, 104}, Torch},
		}
		frozen := make([]byte, CS*CS*Height)
		for i := range frozen {
			if i < 4096 {
				frozen[i] = Stone
			}
		}
		frozen[offset(1, 22, 4)] = Glass
		d.World.Frozen = []FrozenChunk{{X: -3, Z: -2, Data: frozen}}
		label := fmt.Sprintf("go-%d", gen)
		put(label, d)
		loaded := loadGame(filepath.Join(dir, label+".json")).W
		f, e := os.Create(filepath.Join(dir, label+".txt"))
		if e != nil {
			t.Fatal(e)
		}
		for _, c := range []ChunkKey{{6, 6}, {-3, -2}, {-4, -3}, {2, -5}, {7, 8}, {257, 0}, {264, 0}, {300, 2}} {
			if !loaded.validWorldChunk(c.X, c.Z) {
				fmt.Fprintf(f, "%d %d 0 0\n", c.X, c.Z)
				continue
			}
			chunk := loaded.chunk(c.X, c.Z)
			h := fnv.New64a()
			h.Write(chunk.Data[:])
			fmt.Fprintf(f, "%d %d 1 %016x\n", c.X, c.Z, h.Sum64())
		}
		if e = f.Close(); e != nil {
			t.Fatal(e)
		}
		if gen == 14 {
			d.World.Gen = 6
			put("old-go", d)
			d.World.Gen = 15
			put("future-go", d)
			d.World.Gen = 14
			tail := ChestState{Pos: Pos{107, 49, 104}}
			tail.Bag[32] = Stack{ID: "coal", N: 3}
			d.World.Edits = append(d.World.Edits, Edit{tail.Pos, Chest})
			d.Chests = []ChestState{tail}
			put("chest-tail", d)
			d.Chests = nil
			p.Bag[13].ID = "unrepresentable"
			put("unknown-item", d)
			p.Bag[13].ID = "iron_pick"
			d.World.Edits = append(d.World.Edits, Edit{Pos{104, 50, 104}, Stone})
			put("buried-profile", d)
			d.World.Edits = d.World.Edits[:len(d.World.Edits)-1]
			duplicate := *p
			d.Players["synth-duplicate-not-retained"] = &duplicate
			put("duplicate-profile", d)
		}
	}
}
