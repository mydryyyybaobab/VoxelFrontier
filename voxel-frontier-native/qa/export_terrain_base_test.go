package main
import("fmt";"hash/fnv";"os";"testing")
func (w *World) baseParityChunk(cx,cz int)*Chunk {
 if w.depthsChunk(cx,cz){return w.generateDepths(cx,cz)}
 c:=&Chunk{}
 ores:=w.oreDeposits(cx,cz)
 for lz:=0;lz<CS;lz++ {for lx:=0;lx<CS;lx++{
  x,z:=cx*CS+lx,cz*CS+lz;h:=w.terrain(x,z)
  bio:="meadow";if w.Gen>=2{bio=w.climate(x,z)}
  for y:=0;y<=h;y++{
   b:=Stone
   switch {case y==0:b=Stone
    case w.Gen<2&&h<=15&&y>=h-3:b=Sand
    case w.Gen>=2&&(h<=Sea+1||bio=="desert")&&y>=h-4:b=Sand
    case y==h&&bio=="snow":b=Snow
    case y==h:b=Grass
    case y>=h-3:b=Dirt}
   if y>1&&y<h-4 {
    if noise3(float64(x)/12,float64(y)/8,float64(z)/12,w.Seed+29)>.57 {continue}
    if ore,ok:=ores[Pos{x,y,z}];ok{b=ore}
   }
   c.Data[offset(lx,y,lz)]=b
  }
  if w.Gen>=2{for y:=h+1;y<=Sea;y++{c.Data[offset(lx,y,lz)]=Water}}
  if w.Gen>=2&&bio=="desert"&&h>Sea+1&&hash(x,73,z,w.Seed)%1000<3{
   c.Data[offset(lx,h+1,lz)]=Cactus
   if h+2<Height{c.Data[offset(lx,h+2,lz)]=Cactus}
  }
 }}
 // Evaluate trees beyond chunk edges so trunks and crowns meet seamlessly.
 for z:=cz*CS-3;z<cz*CS+CS+3;z++ {for x:=cx*CS-3;x<cx*CS+CS+3;x++{
  if !w.tree(x,z){continue}
  put:=func(a,y,b int,id byte){if floorDiv(a,CS)!=cx||floorDiv(b,CS)!=cz||y>=Height{return};i:=offset(local(a),y,local(b));if c.Data[i]==Air||woodBlock(id)&&foliage(c.Data[i]){c.Data[i]=id}}
  w.treeShape(x,z,put)
 }}
 return c
}

func TestExportTerrainBase(t *testing.T) {
 f,err:=os.Create("terrain-base-parity.txt");if err!=nil{t.Fatal(err)};defer f.Close()
 for _,s:=range []uint32{0,1,184763,4294967295}{
  for _,g:=range []int{1,2,3,4,currentGeneration}{
   w:=loadWorld("");w.Seed=s;w.Gen=g
   for _,chunk:=range [][2]int{{0,0},{1,0},{0,1},{-1,-1},{3,-3},{-4,7},{-73,100},{126,-127}}{
    x,z:=chunk[0],chunk[1];c:=w.baseParityChunk(x,z);h:=fnv.New64a();h.Write(c.Data[:]);
    if _,err:=fmt.Fprintf(f,"%d %d %d %d %016x\n",s,g,x,z,h.Sum64());err!=nil{t.Fatal(err)}
   }
  }
 }
}
