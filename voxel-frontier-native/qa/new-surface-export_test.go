package main
import("fmt";"math";"os";"testing";"time")
func TestExportNativeSurfaceSpawn(t *testing.T) {
 out:=os.Getenv("VF_SURFACE_FIXTURES");if out==""{t.Skip("fixture only")}
 f,err:=os.Create(out);if err!=nil{t.Fatal(err)};defer f.Close()
 now:=time.Unix(50,0)
 for i:=0;i<96;i++{
  w:=loadWorld("");w.Seed=uint32(i)*391751+184763
  g:=newGame(w);g.tick=39;g.rng=uint32(i)*319751+1234567
  x,z:=((i*103)%757)-378,((i*241)%777)-386
  if i%6==5{x=2045}
  skip:=false;for _,v:=range w.villagesAround(x,z){
   if math.Hypot(float64(v.X-x)-.5,float64(v.Z-z)-.5)<=42{skip=true}
  };if skip{continue}
  p:=&Player{ID:"fixture",Pos:Vec{float64(x)+.5,50,float64(z)+.5},HP:20,Food:20,Seen:now,lastActivity:now}
  g.Players[p.ID]=p
  if i%2==1{g.Time=400}
  before:=g.rng;g.stepAt(.05,now)
  m:=0;X,Y,Z,h,yaw:=0.,0.,0.,0.,0.
  if len(g.Mobs)==1{v:=g.Mobs[0];X,Y,Z,h,yaw=v.Pos.X,v.Pos.Y,v.Pos.Z,v.HP,v.Yaw
   switch v.Kind{case "zombie":m=1;case "pig":m=2;case "sheep":m=3;default:t.Fatal(v.Kind)}
  }else if len(g.Mobs)!=0{t.Fatal("unexpected extra mob")}
  fmt.Fprintf(f,"%d %d %d %.17g %.17g %.17g %d %.17g %.17g %.17g %.17g %.17g\n",w.Seed,before,g.rng,p.Pos.X,g.Time,p.Pos.Z,m,X,Y,Z,h,yaw)
 }
}
