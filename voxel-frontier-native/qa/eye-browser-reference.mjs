import {spawnSync} from 'node:child_process';
import {makeEyeRenderer} from '../../coop-tuning/voxel-frontier/web/render-eye.js';
const ids=[45,55,28,46,50,16,42,59,67,33,35,80,81,85,116,72,68,15,14,24];
function read(x,y,z,mode){
 if(y===19)return 1;
 if(y===21&&z===9&&Math.abs(x)<=10)return ids[x+10]||3;
 if(y===20&&z===8&&Math.abs(x)<=10)return ids[x+10]||3;
 if(y>=20&&y<=23&&z===20&&Math.abs(x)<=20)return 3;
 if(mode===2&&y===24&&Math.abs(x)<9&&Math.abs(z)<16)return 3;
 return 0;
}
const scenes=[
 {w:1280,h:720,p:[.5,20.01,.5,0,-.09,1.62,.04],day:.65,fov:75,range:50,low:false,torch:false},
 {w:640,h:360,p:[-4.2,20.03,4.2,.35,-.2,1.62,0],day:.38,fov:90,range:20,low:true,torch:true},
 {w:360,h:640,p:[1.7,20.03,2.2,-.14,-.09,1.62,0],day:.2,fov:75,range:14,low:true,torch:false},
];
for (const [m,s] of scenes.entries()){
 let out;const canvas={clientWidth:s.w,clientHeight:s.h,getContext:()=>({createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),putImageData:x=>{out=x.data}})};
 const store=new Map();
 for(let cz=-4;cz<=4;cz++)for(let cx=-4;cx<=4;cx++){
  const data=new Uint8Array(16384);
  for(let y=0;y<64;y++)for(let z=0;z<16;z++)for(let x=0;x<16;x++)data[(y*16+z)*16+x]=read(cx*16+x,y,cz*16+z,m);
  store.set(cx+','+cz,{data});
 }
 const renderer=makeEyeRenderer(canvas,store),[x,y,z,yaw,pitch,eye,bob]=s.p;
 renderer.draw({x,y,z,yaw,pitch,eye,bob},s.day,[.3,.4,.5],s.range,[
  {kind:'sheep',pos:{x:2,y:20,z:6}}, {kind:'zombie',pos:{x:-1,y:20,z:11}},{kind:'player',pos:{x:3,y:20,z:17}}
 ],[{pos:{x:0,y:20,z:6}}],{block:{x:0,y:21,z:9}},
 {fov:s.fov,lowMemory:s.low,heldTorch:s.torch,bobber:{x:.4,y:20.9,z:5},biting:m===1},1);
 const result=spawnSync(process.argv[2],[m.toString()],{maxBuffer:4000000});
 if(result.status!==0)throw new Error(String(result.stderr));
 const got=result.stdout;
 if(got.length!==out.length)throw new Error('unexpected framebuffer dimensions');
 let diff=0,backend=0;
 for(let i=0;i<out.length;i+=4){
  if(got[i+3]!==out[i+3])throw new Error(`scene ${m} alpha differs at pixel ${i/4} ${got[i+3]} / ${out[i+3]}`);
  if(!out[i+3])continue;
  backend++;
  for(let j=0;j<3;j++)if(got[i+j]!==out[i+j]){
   diff++;
   if(Math.abs(got[i+j]-out[i+j])>1)throw new Error(`scene ${m} pixel ${i/4} channel ${j} ${got[i+j]} / ${out[i+j]}`);
  }
 }
 console.log(`eye scene ${m}: ${canvas.width}x${canvas.height}, ${backend} solid pixels, ${diff} rounded channel differences`);
}
