package main

import (
	"fmt"
	"math"
	"os"
	"sort"
	"testing"
)

func lsBlocked(w *World, x, z int) bool {
	if w.frozenArea(x, z, surveyStationRadius) {
		return true
	}
	for _, v := range w.villagesAround(x, z) {
		if abs(v.X-x) < 49 && abs(v.Z-z) < 49 {
			return true
		}
	}
	for _, c := range w.campsAround(x, z) {
		if math.Hypot(float64(c.X-x), float64(c.Z-z)) < 29 {
			return true
		}
	}
	return false
}
func TestExportSurveyCParity(t *testing.T) {
	geo, err := os.Create(os.Getenv("VF_SURVEY_GEOMETRY"))
	if err != nil {
		t.Fatal(err)
	}
	defer geo.Close()
	fmt.Fprintln(geo, "/* Generated from Go observatory authors. Final writes retain explicit air. */\n#ifndef VF_LEGACY_SURVEY_GEOMETRY_H\n#define VF_LEGACY_SURVEY_GEOMETRY_H")
	for _, variant := range []struct {
		name  string
		build func(placeBlock)
	}{{"ls_original", buildSurveyStation}, {"ls_redesign", buildRedesignedSurveyStation}} {
		m := map[Pos]byte{}
		variant.build(func(x, y, z int, b byte) { m[Pos{x, y, z}] = b })
		ff := make([]Pos, 0, len(m))
		for p := range m {
			ff = append(ff, p)
		}
		sort.Slice(ff, func(i, j int) bool {
			a, b := ff[i], ff[j]
			if a.Y != b.Y {
				return a.Y < b.Y
			}
			if a.Z != b.Z {
				return a.Z < b.Z
			}
			return a.X < b.X
		})
		fmt.Fprintf(geo, "static const LSWrite %s[]={\n", variant.name)
		for i, p := range ff {
			if i%6 == 0 {
				fmt.Fprint(geo, " ")
			}
			fmt.Fprintf(geo, "{%d,%d,%d,%d},", p.X, p.Y, p.Z, m[p])
			if i%6 == 5 || i+1 == len(ff) {
				fmt.Fprintln(geo)
			}
		}
		fmt.Fprintln(geo, "};")
	}
	fmt.Fprintln(geo, "#endif")
	f, err := os.Create(os.Getenv("VF_SURVEY_FIXTURES"))
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	cells, clipped, carved, legacySites, redesignedSites, disabled, rotations := 0, 0, 0, 0, 0, 0, 0
	for _, seed := range []uint32{0, 1, 42, 184763, 918273, 4294967295} {
		for variant := 0; variant < 3; variant++ {
			w := loadWorld("")
			w.Seed = seed
			w.stationVeto = map[ChunkKey]bool{}
			w.legacyStations = map[ChunkKey]bool{}
			if variant == 2 {
				w.Gen = 12
			}
			for cz := -19; cz <= 18; cz++ {
				for cx := -19; cx <= 18; cx++ {
					k := ChunkKey{cx, cz}
					if variant == 1 && hash(cx, 829, cz, seed)%3 == 0 {
						w.stationVeto[k] = true
					}
					if variant == 1 && hash(cx, 834, cz, seed)%2 == 0 {
						s, ok := w.surveyOrigin(cx, cz)
						if ok && hash(cx, 842, cz, seed)%4 == 0 {
							w.frozen[ChunkKey{floorDiv(s.X, CS), floorDiv(s.Z, CS)}] = &Chunk{}
						}
						w.legacyStations[k] = true
					}
				}
			}
			for cz := -19; cz <= 18; cz++ {
				for cx := -19; cx <= 18; cx++ {
					k := ChunkKey{cx, cz}
					s, origin := w.surveyOrigin(cx, cz)
					blocked := origin && lsBlocked(w, s.X, s.Z)
					p, ok := w.surveyStationCellAt(cx, cz)
					if !origin {
						clipped++
					}
					fmt.Fprintf(f, "S %d %d %d %d %t %t %t %d %d %d %d %t %d %d %d %d\n",
						seed, w.Gen, cx, cz, w.stationVeto[k], blocked, origin, s.X, s.Y, s.Z, s.Facing, ok, p.X, p.Y, p.Z, p.Facing)
					cells++
				}
			}
			seen := map[ChunkKey]bool{}
			add := func(cx, cz int) {
				k := ChunkKey{cx, cz}
				if !overworldChunk(cx, cz) || seen[k] {
					return
				}
				seen[k] = true
				mx, mz := floorDiv(cx*CS+8, surveyStationGrid), floorDiv(cz*CS+8, surveyStationGrid)
				var veto, blocked, legacy uint32
				bit := uint32(1)
				for z := mz - 1; z <= mz+1; z++ {
					for x := mx - 1; x <= mx+1; x++ {
						k := ChunkKey{x, z}
						if w.stationVeto[k] {
							veto |= bit
						}
						if w.legacyStations[k] {
							legacy |= bit
						}
						if s, ok := w.surveyOrigin(x, z); ok && lsBlocked(w, s.X, s.Z) {
							blocked |= bit
						}
						bit <<= 1
					}
				}
				b := bwBase(w, cx, cz)
				before := bwBytes(b.Data[:])
				w.buildSurveyStations(b, cx, cz)
				after := bwBytes(b.Data[:])
				if before != after {
					carved++
				}
				fmt.Fprintf(f, "B %d %d %d %d %x %x %x %016x %016x\n", seed, w.Gen, cx, cz, veto, blocked, legacy, before, after)
			}
			for z := -15; z <= 15; z += 3 {
				for x := -15; x <= 15; x += 3 {
					add(x, z)
					if variant == 2 {
						disabled++
					}
				}
			}
			nl, nr := 0, 0
			if variant != 2 {
				for z := -18; z <= 18 && (nr < 8 || (variant == 1 && nl < 8)); z++ {
					for x := -18; x <= 18 && (nr < 8 || (variant == 1 && nl < 8)); x++ {
						s, ok := w.surveyStationCellAt(x, z)
						if !ok {
							continue
						}
						if w.legacyStations[ChunkKey{x, z}] {
							if nl >= 8 {
								continue
							}
							nl++
							legacySites++
						} else {
							if nr >= 8 {
								continue
							}
							nr++
							redesignedSites++
						}
						rotations |= 1 << s.Facing
						for cz := floorDiv(s.Z-13, CS); cz <= floorDiv(s.Z+13, CS); cz++ {
							for cx := floorDiv(s.X-13, CS); cx <= floorDiv(s.X+13, CS); cx++ {
								add(cx, cz)
							}
						}
					}
				}
			}
		}
	}
	t.Logf("%d candidate cells (%d no origin), %d changed chunks, %d original/%d redesign sites, %d inactive-generation checks", cells, clipped, carved, legacySites, redesignedSites, disabled)
	if carved < 300 || legacySites < 40 || redesignedSites < 90 || rotations != 15 || disabled < 600 {
		t.Fatal("insufficient coverage")
	}
}
