package main

import (
	"fmt"
	"os"
	"path/filepath"
	"testing"
)

func orderNumber(s string) int {
	return map[string]int{"timber": 1, "stone": 2, "scout": 3, "torches": 4, "angling": 5, "garden": 6}[s]
}

func TestExportFieldSurvivalParity(t *testing.T) {
	path := os.Getenv("VF_FIELD_FIXTURE")
	f, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	for _, id := range []string{"timber", "stone", "scout", "torches", "angling", "garden"} {
		w := loadWorld("")
		w.Seed = 39
		g := newGame(w)
		p := &Player{ID: "test-player", Name: "QA", Pos: g.spawn(), HP: 20, Food: 20}
		p.initSurvival()
		g.Players[p.ID] = p
		g.Path = filepath.Join(filepath.Dir(path), "synthetic-go-field-"+id+".json")
		when := 90.
		if id == "stone" || id == "torches" {
			when = 601
		}
		if id == "angling" {
			when = 1201
		}
		g.Time = when
		fmt.Fprintf(f, "S %s %d %.9f\n", id, w.Seed, g.Time)
		expected := func(ok bool) {
			view := g.fieldSnapshot(p)
			active, count := 0, 0
			if view.Active != nil {
				active, count = orderNumber(view.Active.ID), view.Active.Count
			}
			claim := 0
			if view.Claimed {
				claim = 1
			}
			good := 0
			if ok {
				good = 1
			}
			flags := 0
			for i, v := range []bool{p.Survival.Wood, p.Survival.Bench, p.Survival.Pick, p.Survival.Fire, p.Survival.Iron} {
				if v {
					flags |= 1 << i
				}
			}
			fmt.Fprintf(f, "E %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", good, view.Day, view.Rev, view.Marks, claim, active, count,
				orderNumber(view.Board[0].ID), orderNumber(view.Board[1].ID), orderNumber(view.Board[2].ID),
				p.Bag.count("torch"), p.Bag.count("bread"), p.Bag.count("bandage"), flags)
		}
		expected(true)
		action := func(letter string, order string) {
			method := map[string]string{"A": "fieldAccept", "K": "fieldClaim", "C": "fieldCancel"}[letter]
			fmt.Fprintf(f, "%s %s\n", letter, order)
			expected(g.action(p, Action{Kind: method, ID: order}) == nil)
		}
		save := func() {
			fmt.Fprintln(f, "R")
			g.Changed = true
			if err := g.save(); err != nil {
				t.Fatal(err)
			}
			g = loadGame(g.Path)
			w = g.W
			p = g.Players["test-player"]
			if p == nil {
				t.Fatal("missing saved test profile")
			}
			expected(true)
		}
		place := func(letter string, q Pos, block byte) {
			fmt.Fprintf(f, "%s %d %d %d %d\n", letter, q.X, q.Y, q.Z, block)
			if !w.set(q, block) {
				t.Fatal("invalid synthetic field fixture", q)
			}
			if letter == "P" {
				g.fieldMarkSite(p, "torches", q)
			}
			if letter == "G" {
				g.fieldMarkSite(p, "garden", q)
			}
			expected(true)
		}
		mined := func(q Pos, natural bool) {
			b := w.block(q.X, q.Y, q.Z)
			n := 0
			if natural {
				n = 1
			}
			fmt.Fprintf(f, "M %d %d %d %d %d\n", q.X, q.Y, q.Z, b, n)
			g.fieldMined(p, q, b, natural)
			expected(true)
		}
		action("A", "is-not-an-order")
		action("A", id)
		action("A", id)
		action("K", id)
		action("C", id)
		action("A", id)
		switch id {
		case "timber":
			seen := map[Pos]bool{}
			for z := -64; z <= 64 && len(seen) < 4; z++ {
				for x := -64; x <= 64 && len(seen) < 4; x++ {
					if !w.tree(x, z) {
						continue
					}
					h := w.terrain(x, z)
					w.treeShape(x, z, func(a, y, b int, block byte) {
						q := Pos{a, y, b}
						if len(seen) >= 4 || y <= h+4 || !woodBlock(block) || w.block(a, y, b) != block || seen[q] {
							return
						}
						seen[q] = true
						if len(seen) == 1 {
							mined(q, false)
						}
						mined(q, true)
					})
				}
			}
			if len(seen) != 4 {
				t.Fatal("need four real trunks above old heuristic")
			}
		case "stone":
			actual := []Pos{}
			for z := -12; z <= 12 && len(actual) < 5; z++ {
				for x := -12; x <= 12 && len(actual) < 5; x++ {
					q := Pos{x, 3, z}
					if w.block(x, 3, z) == Stone {
						actual = append(actual, q)
					}
				}
			}
			if len(actual) != 5 {
				t.Fatal("not enough stones")
			}
			mined(actual[0], false)
			for _, q := range actual {
				mined(q, true)
			}
			found := false
			for cz := -10; cz <= 10 && !found; cz++ {
				for cx := -10; cx <= 10 && !found; cx++ {
					ch := w.chunk(cx, cz)
					for i, b := range ch.Data {
						if b == MossyStone {
							mined(Pos{cx*16 + i%16, i / 256, cz*16 + i/16%16}, true)
							found = true
							break
						}
					}
				}
			}
			if !found {
				t.Fatal("no genuinely generated mossy stone")
			}
		case "scout":
			walked := func(x, z int, y float64, step float64, ground bool) {
				q, old := p.Pos, p.Ground
				p.Pos = Vec{float64(x) + .5, y, float64(z) + .5}
				p.Ground = ground
				b := p.Pos
				b.X -= step
				k := 0
				if ground {
					k = 1
				}
				fmt.Fprintf(f, "W %d %d %.9f %.9f %d\n", x, z, y, step, k)
				g.fieldWalked(p, b)
				p.Pos, p.Ground = q, old
				expected(true)
			}
			x, z := -56, -56
			place("B", Pos{x, 48, z}, Glass) // synthetic elevated glass establishes a visible ground classification test.
			walked(x, z, 48, .15, true)
			walked(x, z, 49, .15, false)
			walked(x, z, 49, .60, true)
			walked(x, z, 49, .15, true)
			walked(x, z, 49, .15, true) // duplicate center
			for j := 1; j <= 3; j++ {
				x, z := 72+16*j, 104
				place("B", Pos{x, 49, z}, Stone)
				walked(x, z, 50, .15, true)
			}
		case "torches":
			for j := 0; j < 3; j++ {
				place("P", Pos{60 + j, 49, 60}, Torch)
			}
			place("B", Pos{60, 49, 60}, Air)
			action("K", id)
			place("P", Pos{63, 49, 60}, Torch)
		case "garden":
			for j := 0; j < 3; j++ {
				q := Pos{60 + j, 49, 60}
				place("G", q, YoungCarrot)
				if j == 0 {
					place("G", q, YoungCarrot)
				}
			}
		case "angling":
			for j := 0; j < 3; j++ {
				q := Pos{70 + j, 19, 78}
				fmt.Fprintf(f, "F %d %d %d\n", q.X, q.Y, q.Z)
				g.fieldAngled(p, q)
				expected(true)
			}
		}
		save()
		action("K", id)
		action("K", id)
		action("A", "scout")
		g.Time = when + 3600
		fmt.Fprintf(f, "D %.9f\n", g.Time)
		expected(true)
		action("A", id)
		// Second slot for each order runs through claim again to verify one-time supplies.
		def := fieldOrdersByID[id]
		if p.FieldOrders != nil && p.FieldOrders.ID == id {
			// Authoritative hook interface, not an assertion of a second natural playthrough.
			for i := 0; i < def.goal; i++ {
				fmt.Fprintf(f, "H %s %d\n", id, i)
				q := Pos{72 + i, 49, 72}
				if id == "stone" || id == "timber" || id == "angling" {
					p.FieldOrders.Count++
					p.FieldOrders.Rev++
					g.Changed = true
				} else {
					if id == "torches" {
						w.set(q, Torch)
					}
					if id == "scout" {
						q = Pos{7 + i, 0, 7}
					}
					g.fieldMarkSite(p, id, q)
				}
				expected(true)
			}
			action("K", id)
			save()
		}
	}
}
