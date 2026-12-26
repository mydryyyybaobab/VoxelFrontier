package main

import (
 "fmt"
 "os"
 "testing"
)

func TestExportDepthsFlight(t *testing.T){
 path:=os.Getenv("VF_DEPTHS_FLIGHT");if path==""{t.Skip("export only")}
 f,err:=os.Create(path);if err!=nil{t.Fatal(err)};defer f.Close()
 for scenario:=0;scenario<7;scenario++ {
  g:=newGame(loadWorld(""))
  x,z,y:=4119,4,40
  c:=&Chunk{}
  g.W.frozen[ChunkKey{floorDiv(x,16),floorDiv(z,16)}]=c
  p:=&Player{Pos:Vec{float64(x)+4.5,float64(y),float64(z)+.5},HP:20}
  switch scenario{
   case 1:c.Data[offset(local(x+2),y+1,local(z))]=Stone
   case 2:p.Grace=1
   case 3:p.Hurt=1
   case 4:p.Pos.Z+=.8
   case 5:p.Crouching=true
  }
  kind:="arrow";speed,life:=10.2,1.45
  if scenario==6{kind="ember";speed,life=6.1,2.3}
  shot:=Vec{float64(x)+.5,float64(y)+1.54,float64(z)+.5}
  g.depthsShots=[]depthsShot{{Kind:kind,Pos:shot,Yaw:1.5707963267948966,Speed:speed,Left:life}}
  for j:=0;j<50;j++ {
   g.tickDepthsShots([]*Player{p},.05)
   fmt.Fprintf(f,"%d %d %.17g %d",scenario,j,p.HP,len(g.depthsShots))
   if len(g.depthsShots)>0{s:=g.depthsShots[0];fmt.Fprintf(f," %.17g %.17g %.17g %.17g",s.Pos.X,s.Pos.Y,s.Pos.Z,s.Left)}
   fmt.Fprintln(f)
  }
 }
}
