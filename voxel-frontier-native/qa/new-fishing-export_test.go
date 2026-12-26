package main

import (
	"fmt"
	"os"
	"testing"
)

func TestExportNativeFishing(t *testing.T) {
	f, e := os.Create(os.Getenv("VF_NATIVE_FISH"))
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	for layout := 0; layout < 4; layout++ {
		w := loadWorld("")
		w.Seed = 184763
		for x := -5; x <= 5; x++ {
			for z := -3; z <= 14; z++ {
				for y := 42; y <= 48; y++ {
					b := byte(Air)
					if y == 42 {
						b = Stone
					}
					if z >= 3 && z <= 11 && x >= -3 && x <= 3 && (y == 43 || y == 44) {
						b = Water
						if layout == 1 && y == 44 {
							b = Flow3
						}
					}
					if layout == 2 && z == 2 && x == 0 && (y == 45 || y == 46) {
						b = DoorX
						if y == 46 {
							b = DoorTopX
						}
					}
					if layout == 3 && z == 3 && x == 0 && y == 45 {
						b = Torch
					}
					w.record(Pos{x, y, z}, b)
				}
			}
		}
		g := newGame(w)
		for i := 0; i < 12; i++ {
			for j := 0; j < 9; j++ {
				yaw := float64(i-6) * .1
				pitch := -.1 - float64(j)*.07
				p := &Player{Pos: Vec{.5, 45.01, .5}, Input: Input{Yaw: yaw, Pitch: pitch}}
				c, ok := g.castPoint(p)
				if !ok {
					fmt.Fprintf(f, "%d %.17g %.17g 0 0 0 0 0 0 0 0\n", layout, yaw, pitch)
					continue
				}
				deep := 0
				if w.deepOpenWater(c.Cell) {
					deep = 1
				}
				fmt.Fprintf(f, "%d %.17g %.17g 1 %d %d %d %.17g %.17g %.17g %d\n", layout, yaw, pitch, c.Cell.X, c.Cell.Y, c.Cell.Z, c.Bobber.X, c.Bobber.Y, c.Bobber.Z, deep)
			}
		}
	}
}
