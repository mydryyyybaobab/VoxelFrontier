package main

import (
	"fmt"
	"math/rand"
	"os"
	"testing"
)

func TestExportBrowserBlockRay(t *testing.T) {
	path := os.Getenv("VF_RAY_FIXTURES")
	if path == "" {
		t.Skip("fixture only")
	}
	file, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	defer file.Close()
	rng := rand.New(rand.NewSource(92185201))
	rr := func() float64 { return rng.Float64() }
	for _, id := range []byte{3, 16, 45, 46, 47, 48, 49, 50, 51, 52, 53, 55, 67, 80, 81, 82, 83, 84, 85, 86, 112, 113, 114, 115, 116, 117, 118} {
		for mask := 0; mask < 16; mask++ {
			if id != Vine && mask != 0 {
				continue
			}
			w := loadWorld("")
			c := &Chunk{}
			w.frozen[ChunkKey{0, 0}] = c
			c.Data[offset(8, 21, 8)] = id
			c.Data[offset(8, 19, 8)] = Stone
			c.Data[offset(8, 21, 11)] = Stone
			for i, d := range [][2]int{{-1, 0}, {1, 0}, {0, -1}, {0, 1}} {
				if mask&(1<<i) != 0 {
					c.Data[offset(8+d[0], 21, 8+d[1])] = Stone
				}
			}
			g := &Game{W: w}
			for j := 0; j < 200; j++ {
				o := Vec{8.5 + rr()*4 - 2, 21.5 + rr()*4 - 2, 8.5 + rr()*4 - 2}
				d := Vec{8 + rr() - o.X, 21 + rr() - o.Y, 8 + rr() - o.Z}
				if j%3 == 0 {
					d = Vec{0, -1, 0}
				} else if j%3 == 1 {
					d = Vec{0, 0, 1}
				}
				if j%25 == 0 {
					o = Vec{8, 22, 8}
					d = Vec{1, -1, 1}
				}
				if j%31 == 0 {
					o = Vec{8.5, 21.5, 8.5}
					d = Vec{}
				}
				limit := rr() * 4
				hit, dist := g.blockRay(o, d, limit)
				q, n, b := Pos{}, Pos{}, byte(0)
				if hit != nil {
					q, n = hit.Block, hit.Normal
					b = w.block(q.X, q.Y, q.Z)
				}
				fmt.Fprintf(file, "%d %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g %d %d %d %d %d %d %d %.17g\n", id, mask, o.X, o.Y, o.Z, d.X, d.Y, d.Z, limit, b, q.X, q.Y, q.Z, n.X, n.Y, n.Z, dist)
			}
		}
	}
}
