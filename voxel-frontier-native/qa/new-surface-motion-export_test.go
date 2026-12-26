package main

import ("fmt";"os";"testing";"time")

func TestExportNativeSurfaceMotion(t *testing.T){
 path:=os.Getenv("VF_SURFACE_MOTION_FIXTURES");if path==""{t.Skip("fixture only")}
 f,err:=os.Create(path);if err!=nil{t.Fatal(err)};defer f.Close()
 now:=time.Unix(50,0)
 for s:=0;s<4;s++{
  w:=loadWorld("");w.Seed=184763
  for cx:=-1;cx<=1;cx++{for cz:=-1;cz<=1;cz++{
   c:=&Chunk{};for x:=0;x<16;x++{for z:=0;z<16;z++{c.Data[offset(x,43,z)]=Stone}}
   w.frozen[ChunkKey{cx,cz}]=c
  }}
  g:=newGame(w)
  p:=&Player{ID:"fixture",Pos:Vec{.5,44.01,.5},HP:20,Food:20,Seen:now,lastActivity:now,Ground:true}
  g.Players[p.ID]=p
  kind:=[]string{"pig","sheep","zombie","zombie"}[s]
  m:=&Mob{Kind:kind,Pos:Vec{4.5,44.01,.5},Yaw:1.25,HP:18,Ground:true,Turn:.7}
  if s==1{m.Aggro=8;m.VY=3.2;m.Knock=Vec{4.8,0,0}}
  if s==3{m.Pos.X=13.5;m.Aggro=4;m.LastSight=Vec{4,44.01,.5}}
  g.Mobs=[]*Mob{m}
  for i:=0;i<80;i++{
   p.Pos=Vec{.5,44.01,.5};p.VY=0;p.Knock=Vec{};p.Ground=true;p.Hurt=10
   g.tick=1;g.stepAt(.05,now)
   fmt.Fprintf(f,"%d %d %.17g %.17g %.17g %.17g %.17g %.17g %.17g %t %d\n",s,i,m.Pos.X,m.Pos.Y,m.Pos.Z,m.VY,m.Yaw,m.Aggro,m.Turn,m.Ground,g.rng)
  }
 }
}
