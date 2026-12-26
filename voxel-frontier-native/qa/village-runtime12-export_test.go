package main

import (
 "bufio"
 "fmt"
 "os"
 "sort"
 "testing"
)

// Export unmodified generated chunk bytes for actual fresh Crossroads sites,
// not synthetic paint fixtures, across each biome and orientation.
func TestExportNative12NaturalVillages(t *testing.T) {
 path:=os.Getenv("VF_VILLAGE12_FIX")
 if path=="" {t.Skip("set output prefix")}
 meta,err:=os.Create(path+".txt");if err!=nil{t.Fatal(err)};defer meta.Close()
 raw,err:=os.Create(path+".bin");if err!=nil{t.Fatal(err)};defer raw.Close()
 m:=bufio.NewWriter(meta);b:=bufio.NewWriter(raw)
 bios:=map[string]int{"meadow":1,"forest":2,"desert":3,"acacia":4,"birch":5,"cherry":6,"snow":7,"ocean":8}
 roles:=map[string]int{"Фермер":8,"Рыбак":10,"Плотник":11,"Каменщик":12}
 count:=map[[2]int]int{};sites,chunks:=0,0
 seeds:=[]uint32{6042,6257,0,1,2,42,76,184763,918273,4294967295,39,23}
 type cell struct{i,j int};var cells []cell
 for j:=-16;j<16;j++ { for i:=-16;i<16;i++ {cells=append(cells,cell{i,j})}}
 sort.SliceStable(cells,func(i,j int)bool{a,b:=cells[i],cells[j];return a.i*a.i+a.j*a.j < b.i*b.i+b.j*b.j})
 for _,seed:=range seeds {
  w:=loadWorld("");w.Seed=seed
  if w.Gen!=14 || !w.wovenCaves || !w.spruceSpecies {t.Fatalf("unexpected fresh generation %+v",w.Gen)}
  for _,q:=range cells { i,j:=q.i,q.j
   v,ok:=w.villageCellAt(i,j);if !ok{continue}
   plan:=villagePlanAt(v);bio:=bios[v.Biome];key:=[2]int{bio,plan.turn}
   if count[key]>=1{continue};if bio==0 || plan.turn<0 || plan.turn>3 || len(plan.houses)!=8 {t.Fatal("bad Crossroads plan")}
   count[key]++; sites++
   x0,x1:=max(-128,floorDiv(v.X-42,CS)),min(127,floorDiv(v.X+42,CS));z0,z1:=max(-128,floorDiv(v.Z-42,CS)),min(127,floorDiv(v.Z+42,CS))
   fmt.Fprintf(m,"V %d %d %d %d %d %d %d %d %d %d\n",seed,i,j,v.X,v.Y,v.Z,bio,plan.turn,len(plan.houses),(x1-x0+1)*(z1-z0+1))
   for k:=0;k<2;k++ { pro:=professionFor(v,k);fmt.Fprintf(m,"O %d %d\n",roles[pro.label],len(pro.offers));for _,o:=range pro.offers{fmt.Fprintf(m,"I %s %s %d %s %d\n",o.ID,o.Cost,o.N,o.Reward,o.Count)} }
   for z:=z0;z<=z1;z++ {for x:=x0;x<=x1;x++{c:=w.generate(x,z);fmt.Fprintf(m,"C %d %d\n",x,z);if _,err=b.Write(c.Data[:]);err!=nil{t.Fatal(err)};chunks++}}
   t.Logf("seed %d %s turn %d at %d,%d",seed,v.Biome,plan.turn,v.X,v.Z)
  }
  if len(count)==32{break}
 }
 if err=m.Flush();err!=nil{t.Fatal(err)};if err=b.Flush();err!=nil{t.Fatal(err)}
 if len(count)!=32 {t.Fatalf("not all 32 biome/facing combinations: %+v",count)}
 t.Logf("natural sites: %d; complete chunk byte fixtures: %d; bytes: %d",sites,chunks,chunks*CS*CS*Height)
}
