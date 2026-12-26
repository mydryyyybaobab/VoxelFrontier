package main

import (
	"encoding/json"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"testing"
)

func TestExportFrozenFieldOrder(t *testing.T) {
	dir := os.Getenv("VF_FROZEN_FIELD_QA")
	if dir == "" {
		t.Fatal("VF_FROZEN_FIELD_QA required")
	}
	targets := []Pos{{100, 50, 102}, {102, 50, 100}, {100, 50, 98}}
	c := ChunkKey{6, 6}
	frozen := make([]byte, CS*Height*CS)
	for z := 0; z < CS; z++ {
		for x := 0; x < CS; x++ {
			frozen[offset(x, 48, z)] = Stone
		}
	}
	for _, q := range targets {
		frozen[offset(local(q.X), q.Y, local(q.Z))] = Stone
	}
	p := &Player{Name: "Измерение", Pos: Vec{100.5, 49.01, 100.5}, HP: 20, Food: 20, Oxygen: 20}
	p.Bag[0] = Stack{ID: "stone_pick", N: 1, Dur: 128}
	d := DiskGame{World: DiskWorld{Seed: 42, Gen: 14, SpruceSpecies: true, DepthsLayout: depthsExpanseLayout,
		CaveLayout: caveWovenLayout, SurveyRedesign: true, RampPatch: true,
		// The historical record intentionally differs from the immutable bytes:
		// its presence, not its block value, disqualifies the visible stone.
		Edits: []Edit{{targets[0], Dirt}}, Frozen: []FrozenChunk{{X: c.X, Z: c.Z, Data: frozen}}},
		Time: 90, Players: map[string]*Player{"synthetic-no-account-key": p}}
	path := filepath.Join(dir, "frozen-edit.json")
	raw, e := json.Marshal(d)
	if e != nil {
		t.Fatal(e)
	}
	if e = os.WriteFile(path, raw, 0600); e != nil {
		t.Fatal(e)
	}
	g := loadGame(path)
	p = g.Players["synthetic-no-account-key"]
	if g.W.Edits[targets[0]] != Dirt || g.W.block(100, 50, 102) != Stone {
		t.Fatal("frozen bytes did not win")
	}
	if e = g.action(p, Action{Kind: "fieldAccept", ID: "stone"}); e != nil {
		t.Fatal(e)
	}
	out, e := os.Create(filepath.Join(dir, "expected.txt"))
	if e != nil {
		t.Fatal(e)
	}
	defer out.Close()
	for i, q := range targets {
		from := p.Pos.add(Vec{0, p.eye(), 0})
		d := Vec{float64(q.X) + .5 - from.X, float64(q.Y) + .5 - from.Y, float64(q.Z) + .5 - from.Z}
		p.Input = Input{Attack: true, Yaw: math.Atan2(d.X, d.Z), Pitch: math.Atan2(d.Y, math.Hypot(d.X, d.Z))}
		p.Target = g.aim(p)
		if p.Target == nil || p.Target.Block != q {
			t.Fatalf("aim mismatch at %v got %+v", q, p.Target)
		}
		for n := 0; n < 70 && g.W.block(q.X, q.Y, q.Z) != Air; n++ {
			g.attack(p, .05)
		}
		view := g.fieldSnapshot(p)
		if g.W.block(q.X, q.Y, q.Z) != Air || view.Active == nil || view.Active.Count != i || view.Rev != uint64(i+1) {
			t.Fatalf("unexpected field progress %d: %+v", i, view)
		}
		fmt.Fprintf(out, "%d %d %d %d %d\n", q.X, q.Y, q.Z, view.Active.Count, view.Rev)
	}
}
