package main

import (
	"fmt"
	"hash/fnv"
	"os"
	"testing"
)

func TestExportNativeRuntimeWorld(t *testing.T) {
	name := os.Getenv("VF_RUNTIME_FIXTURES")
	if name == "" {
		t.Skip("runtime fixtures")
	}
	f, err := os.Create(name)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	for _, seed := range []uint32{184763, 0, 1, 0xffffffff, 7, 128054, 4317, 7746641, 987654321, 9843, 150, 43} {
		w := loadWorld("")
		w.Seed = seed
		g := newGame(w)
		p := g.spawn()
		fmt.Fprintf(f, "P %d %.17g %.17g %.17g\n", seed, p.X, p.Y, p.Z)
		coords := []ChunkKey{{0, 0}, {-1, 0}, {0, -1}, {floorDiv(int(p.X), CS), floorDiv(int(p.Z), CS)}, {-15, -10}, {2, 1}, {2, 3}, {18, 4}, {127, 127}, {-128, -128}, {257, 0}, {260, 0}, {280, -12}, {303, 23}}
		for _, q := range coords {
			c := w.generate(q.X, q.Z)
			h := fnv.New64a()
			h.Write(c.Data[:])
			fmt.Fprintf(f, "C %d %d %016x\n", q.X, q.Z, h.Sum64())
		}
	}
}
