package main

import (
	"bufio"
	"fmt"
	"hash/fnv"
	"io"
	"os"
	"sort"
	"testing"
)

var slBiomes = []string{"meadow", "forest", "desert", "acacia", "birch", "cherry", "snow", "ocean"}
var slRole = map[string]int{"smith": 1, "cottage": 2, "hall": 3, "barn": 4, "inn": 5, "bakery": 6, "store": 7}

type slBrush map[Pos]byte

func (m slBrush) put(x, y, z int, b byte) { m[Pos{x, y, z}] = b }

type slHome struct {
	role, w, d, h int
	kind          string
}

func slSpans(t *testing.T, out io.Writer, name string, m slBrush, margin int) {
	t.Helper()
	p := make([]Pos, 0, len(m))
	for q := range m {
		if q.X < -margin || q.X > margin || q.Z < -margin || q.Z > margin || q.Y < -12 || q.Y >= Height {
			t.Fatalf("%s unexpected brush coordinate %+v", name, q)
		}
		p = append(p, q)
	}
	sort.Slice(p, func(i, j int) bool {
		if p[i].Y != p[j].Y {
			return p[i].Y < p[j].Y
		}
		if p[i].Z != p[j].Z {
			return p[i].Z < p[j].Z
		}
		return p[i].X < p[j].X
	})
	fmt.Fprintf(out, "static const SXSiteSpan %s[]={\n", name)
	line := 0
	for i := 0; i < len(p); {
		q, b := p[i], m[p[i]]
		k := i + 1
		for k < len(p) && p[k].Y == q.Y && p[k].Z == q.Z && p[k].X == q.X+k-i && m[p[k]] == b {
			k++
		}
		if line == 0 {
			fmt.Fprint(out, " ")
		}
		fmt.Fprintf(out, "{%d,%d,%d,%d,%d},", q.X, q.Y, q.Z, k-i, b)
		line++
		if line == 7 {
			fmt.Fprintln(out)
			line = 0
		}
		i = k
	}
	if line != 0 {
		fmt.Fprintln(out)
	}
	fmt.Fprintln(out, "};")
	if len(p) == 0 {
		t.Fatalf("empty %s", name)
	}
}
func slGroup(layout int) int {
	if layout >= 12 {
		return 3
	}
	if layout == 11 {
		return 2
	}
	if layout >= 9 {
		return 1
	}
	return 0
}
func slPalette(bio string, g int) villagePalette {
	m := villageMaterials(bio)
	if g >= 1 && !m.flat && !m.snow {
		m.roof = Planks
	}
	return m
}
func slPaintHome(put placeBlock, h HousePlan, m villagePalette, g int) {
	switch g {
	case 3:
		buildQuarterHouse(put, h, m)
	case 2:
		buildSquareHome(put, h, m)
	default:
		buildHomestead(put, h, m)
		if g == 1 {
			finishTraditionalHouse(put, h, m)
		}
	}
}
func slDimensions(g int) []slHome {
	set := map[slHome]bool{}
	for layout := 8; layout <= 13; layout++ {
		if slGroup(layout) != g {
			continue
		}
		for x := 0; x < 128; x++ {
			for _, h := range villagePlanAt(Village{X: x, Z: 97, Layout: layout}).houses {
				set[slHome{slRole[h.Kind], h.W, h.D, h.H, h.Kind}] = true
			}
		}
	}
	out := make([]slHome, 0, len(set))
	for k := range set {
		out = append(out, k)
	}
	sort.Slice(out, func(i, j int) bool {
		a, b := out[i], out[j]
		if a.role != b.role {
			return a.role < b.role
		}
		if a.w != b.w {
			return a.w < b.w
		}
		if a.d != b.d {
			return a.d < b.d
		}
		return a.h < b.h
	})
	return out
}
func slCheckHome(t *testing.T, q slBrush, h HousePlan, m villagePalette, g int) {
	t.Helper()
	for f := 0; f < 4; f++ {
		real := slBrush{}
		test := h
		test.X = -103
		test.Z = 81
		test.Facing = f
		slPaintHome(real.put, test, m, g)
		if len(real) != len(q) {
			t.Fatalf("%+v group %d rotation %d count %d/%d", h, g, f, len(real), len(q))
		}
		for pos, b := range q {
			x, z := rotated(pos.X, pos.Z, f)
			key := Pos{test.X + x, pos.Y, test.Z + z}
			if f%2 == 1 {
				switch b {
				case DoorX, DoorOpenX, DoorTopX, DoorTopOpenX:
					b++
				}
			}
			if got, ok := real[key]; !ok || got != b {
				t.Fatalf("%+v group %d rotation %d coordinate %+v block %d/%d %t", h, g, f, key, got, b, ok)
			}
		}
	}
}

func TestExportStructureLegacyVillageTables(t *testing.T) {
	path := os.Getenv("VF_LEGACY_VILLAGE_TABLES")
	if path == "" {
		t.Skip("set VF_LEGACY_VILLAGE_TABLES")
	}
	f, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	out := bufio.NewWriter(f)
	fmt.Fprintln(out, "/* Generated from Go historical village painters, not manually edited. */\n#ifndef STRUCTURE_LEGACY_TABLES_H\n#define STRUCTURE_LEGACY_TABLES_H")
	checked, homes := 0, 0
	for i, bio := range slBiomes {
		v := Village{Y: 25, Biome: bio, Layout: 6}
		l := slBrush{}
		vfLegacy6Paint(v, l.put)
		slSpans(t, out, fmt.Sprintf("sl_gen6_%d", i), l, 30)
		for odd := 0; odd < 2; odd++ {
			v.Layout = 7
			v.X = 0
			for int(hash(v.X, 117, v.Z, 812)%2) != odd {
				v.X++
			}
			l := slBrush{}
			vfLegacy7Paint(v, l.put)
			slSpans(t, out, fmt.Sprintf("sl_gen7_%d_%d", i, odd), l, 31)
		}
		for g := 0; g < 4; g++ {
			m := slPalette(bio, g)
			city := slBrush{}
			if g == 3 {
				buildQuarterMarket(city.put, m)
			} else {
				buildMarket(city.put, m, g != 0)
			}
			slSpans(t, out, fmt.Sprintf("sl_city_%d_%d", i, g), city, 12)
			dims := slDimensions(g)
			for j, key := range dims {
				h := HousePlan{W: key.w, D: key.d, H: key.h, Kind: key.kind}
				q := slBrush{}
				slPaintHome(q.put, h, m, g)
				slCheckHome(t, q, h, m, g)
				slSpans(t, out, fmt.Sprintf("sl_home_%d_%d_%d", i, g, j), q, 10)
				checked += 4
				homes++
			}
		}
	}
	fmt.Fprintln(out, "#define SL_SITE(a) {a,sizeof(a)/sizeof(*(a))}")
	fmt.Fprintln(out, "static const SXSiteTable sl_gen6_tables[8]={")
	for i := range slBiomes {
		fmt.Fprintf(out, " SL_SITE(sl_gen6_%d),\n", i)
	}
	fmt.Fprintln(out, "};\nstatic const SXSiteTable sl_gen7_tables[8][2]={")
	for i := range slBiomes {
		fmt.Fprintf(out, " {SL_SITE(sl_gen7_%d_0),SL_SITE(sl_gen7_%d_1)},\n", i, i)
	}
	fmt.Fprintln(out, "};\nstatic const SXSiteTable sl_city_tables[8][4]={")
	for i := range slBiomes {
		fmt.Fprint(out, " {")
		for g := 0; g < 4; g++ {
			fmt.Fprintf(out, "SL_SITE(sl_city_%d_%d),", i, g)
		}
		fmt.Fprintln(out, "},")
	}
	fmt.Fprintln(out, "};")
	for i := range slBiomes {
		for g := 0; g < 4; g++ {
			fmt.Fprintf(out, "static const SLHomeTable sl_home_keys_%d_%d[]={\n", i, g)
			for j, key := range slDimensions(g) {
				fmt.Fprintf(out, " {%d,%d,%d,%d,SL_SITE(sl_home_%d_%d_%d)},\n", key.role, key.w, key.d, key.h, i, g, j)
			}
			fmt.Fprintln(out, "};")
		}
	}
	fmt.Fprintln(out, "#define SL_KEYS(a) {a,sizeof(a)/sizeof(*(a))}\nstatic const SLHomeList sl_home_lists[8][4]={")
	for i := range slBiomes {
		fmt.Fprint(out, " {")
		for g := 0; g < 4; g++ {
			fmt.Fprintf(out, "SL_KEYS(sl_home_keys_%d_%d),", i, g)
		}
		fmt.Fprintln(out, "},")
	}
	fmt.Fprintln(out, "};\n#undef SL_KEYS\n#undef SL_SITE\n#endif")
	if e = out.Flush(); e != nil {
		t.Fatal(e)
	}
	if e = f.Close(); e != nil {
		t.Fatal(e)
	}
	t.Logf("generated %d exact historical house tables, %d verified rotated variants", homes, checked)
}

func TestExportStructureLegacyVillageParity(t *testing.T) {
	path := os.Getenv("VF_LEGACY_VILLAGE_FIXTURES")
	if path == "" {
		t.Skip("set VF_LEGACY_VILLAGE_FIXTURES")
	}
	f, e := os.Create(path)
	if e != nil {
		t.Fatal(e)
	}
	out := bufio.NewWriter(f)
	rows, changed := 0, 0
	for layout := 4; layout <= 13; layout++ {
		for b, bio := range slBiomes[:7] {
			for k := 0; k < 32; k++ {
				// Test historical worlds and sites kept at old layout in migrated v14.
				gen := layout
				if layout >= 7 && k%2 == 1 {
					gen = 14
				}
				w := loadWorld("")
				w.Gen = gen
				w.Seed = uint32(17 + 7919*k + b*2557)
				if k%7 == 0 {
					w.Seed = ^uint32(0) - w.Seed
				}
				v := Village{X: (k*103+b*79)%2000 - 1000, Z: (k*79+b*59)%1800 - 900, Biome: bio, Layout: layout}
				v.Y = 25 + k%3
				grid := w.villageGrid()
				a, d := floorDiv(v.X, grid), floorDiv(v.Z, grid)
				w.villageCache = map[structureKey]villageCandidate{}
				for j := d - 2; j <= d+2; j++ {
					for i := a - 2; i <= a+2; i++ {
						w.villageCache[structureKey{i, j, gen, w.Seed}] = villageCandidate{}
					}
				}
				w.villageCache[structureKey{a, d, gen, w.Seed}] = villageCandidate{v, true}
				for cz := floorDiv(v.Z-33, CS); cz <= floorDiv(v.Z+33, CS); cz++ {
					for cx := floorDiv(v.X-33, CS); cx <= floorDiv(v.X+33, CS); cx++ {
						c := &Chunk{}
						for i := range c.Data {
							c.Data[i] = byte((i*23 + i/53*17 + 63) % 74)
						}
						pre := *c
						w.buildVillages(c, cx, cz)
						if pre != *c {
							changed++
						}
						sig := fnv.New64a()
						sig.Write(c.Data[:])
						fmt.Fprintf(out, "%d %d %d %d %d %d %d %d %d %016x\n", w.Seed, gen, layout, b+1, v.X, v.Y, v.Z, cx, cz, sig.Sum64())
						rows++
					}
				}
			}
		}
	}
	if e = out.Flush(); e != nil {
		t.Fatal(e)
	}
	if e = f.Close(); e != nil {
		t.Fatal(e)
	}
	t.Logf("%d historical village chunk fixtures (%d changed)", rows, changed)
}
