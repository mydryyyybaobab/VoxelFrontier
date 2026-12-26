package main

import (
	"fmt"
	"os"
	"testing"
	"time"
)

func physicsFixture(s, x, y, z int) byte {
	if y == 20 && (s != 5 || z < 3) {
		return Stone
	}
	if s == 1 && z == 3 && y == 21 {
		return Stone
	}
	if s == 2 && z == 3 && y == 21 {
		return 80
	}
	if s == 2 && z == 4 && y == 21 {
		return 85
	}
	if s == 3 && z >= 0 && z <= 3 && y >= 21 && y <= 22 {
		if y == 21 {
			return Water
		}
		return Flow2
	}
	if s == 3 && z >= 4 && y == 21 {
		return Stone
	}
	if s == 4 && z == 3 && y == 21 {
		return DoorX
	}
	if s == 4 && z == 3 && y == 22 {
		return DoorTopX
	}
	if s == 6 && z >= 2 && z <= 4 && y == 23 {
		return Stone
	}
	return Air
}
func physicsInt(b bool) int {
	if b {
		return 1
	}
	return 0
}
func TestExportBrowserPhysics(t *testing.T) {
	path := os.Getenv("VF_PHYSICS_FIXTURES")
	if path == "" {
		t.Skip("fixture only")
	}
	file, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	now := time.Now()
	for s := 0; s < 8; s++ {
		w := loadWorld("")
		for cz := -1; cz <= 2; cz++ {
			for cx := -1; cx <= 1; cx++ {
				c := &Chunk{}
				for z := 0; z < 16; z++ {
					for x := 0; x < 16; x++ {
						for y := 0; y < 64; y++ {
							c.Data[offset(x, y, z)] = physicsFixture(s, cx*16+x, y, cz*16+z)
						}
					}
				}
				w.frozen[ChunkKey{cx, cz}] = c
			}
		}
		g := newGame(w)
		g.Path = sharedFile
		g.Time = 90
		p := &Player{ID: "p", Pos: Vec{.5, 21.001, .5}, Ground: true, Seen: now, HP: 20, Food: 20, Grace: 10}
		if s == 7 {
			p.Pos.Y = 43
			p.Ground = false
		}
		if s == 0 {
			p.Knock = Vec{1, 0, .5}
		}
		g.Players[p.ID] = p
		for i := 0; i < 100; i++ {
			f, sid := 1., 0.
			if i > 65 {
				f = 0
			}
			if s == 0 && i > 30 && i < 65 {
				sid = .5
			}
			yaw := 0.
			if s == 0 && i > 40 {
				yaw = .34
			}
			in := Input{Forward: f, Strafe: sid, Yaw: yaw, AutoJump: s == 1, Sprint: s == 0, Jump: s == 3 && i < 35, Crouch: s == 5 || s == 6 && i < 17}
			if s == 7 {
				in.Forward = 0
			}
			p.readControls(in, false, now)
			g.Mobs = nil
			g.stepAt(.05, now)
			fmt.Fprintf(file, "%d %d %.17g %.17g %.17g %d %d %d %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %d %d %.17g\n", s, i, in.Forward, in.Strafe, in.Yaw, physicsInt(in.Jump), physicsInt(in.Crouch), physicsInt(in.Sprint), physicsInt(in.AutoJump), p.Pos.X, p.Pos.Y, p.Pos.Z, p.VY, p.Move.X, p.Move.Z, p.Knock.X, p.Knock.Z, physicsInt(p.Ground), physicsInt(p.Crouching), p.HP)
		}
	}
}
