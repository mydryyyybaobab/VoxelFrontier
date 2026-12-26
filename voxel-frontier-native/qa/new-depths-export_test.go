package main
import ("fmt";"os";"testing")
func TestExportNativeDepthsProgress(t *testing.T){
 name:=os.Getenv("VF_DEPTHS_PROGRESS_FIXTURES");if name==""{t.Skip("fixture generator")}
 f,err:=os.Create(name);if err!=nil{t.Fatal(err)};defer f.Close()
 for _,seed:=range []uint32{0,1,2,3,4,5,6,17,184763,4317,0xffffffff}{
  for _,legacy:=range []bool{false,true}{
   g:=newGame(loadWorld(""));g.W.Seed=seed;g.W.depthsLegacy=legacy
   i:=0;if legacy{i=1};site:=g.W.depthsFortress()
   for _,q:= range []Pos{g.W.depthsFortressEntry(),g.W.depthsAltarPos(),g.W.depthsLootPos()}{
    fmt.Fprintf(f,"%d %d %d %d %d ",seed,i,q.X,q.Y,q.Z)
   }
   for _,spec:=range depthsEncounters{
    a:=depthsAnchor(site.At(spec.anchor));fmt.Fprintf(f,"%.8f %.8f %.8f ",a.X,a.Y,a.Z)
   }
   fmt.Fprintln(f)
  }
 }
}
