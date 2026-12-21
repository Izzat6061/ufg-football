// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Keep the FBX garment's own continuous front/back UV charts. A spatial
// nearest-triangle UV transfer can jump charts and paint duplicate collars.
module.exports=function shirtUV(part){
 const uv=part.vertices.map(v=>v.slice(6,8)),triangles=[];
 for(let i=0;i<part.indices.length;i+=3){const points=part.indices.slice(i,i+3).map(id=>uv[id]),front=points.reduce((s,p)=>s+p[1],0)/3>.5;triangles.push({points,front,min:Math.min(...points.map(p=>p[1])),max:Math.max(...points.map(p=>p[1]))});}
 const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
 const ranges=[false,true].map(front=>{const values=uv.filter(p=>(p[1]>.5)===front).map(p=>p[1]);return {min:Math.min(...values),max:Math.max(...values)};});
 for(let i=0;i<uv.length;i++){
  const [u,v]=uv[i],front=v>.5,range=ranges[front?1:0];let min=Infinity,max=-Infinity;
  for(const t of triangles){if(t.front!==front||v<t.min-1e-6||v>t.max+1e-6)continue;
   for(let e=0;e<3;e++){const a=t.points[e],b=t.points[(e+1)%3];if(v<Math.min(a[1],b[1])-1e-6||v>Math.max(a[1],b[1])+1e-6)continue;
    if(Math.abs(b[1]-a[1])<1e-8){min=Math.min(min,a[0],b[0]);max=Math.max(max,a[0],b[0]);continue;}
    const x=a[0]+(b[0]-a[0])*clamp((v-a[1])/(b[1]-a[1]),0,1);min=Math.min(min,x);max=Math.max(max,x);
   }
  }
  if(!Number.isFinite(min)||max-min<.001){min=.24;max=.76;}
  const y=.008+.548*clamp(front?(v-range.min)/(range.max-range.min):(range.max-v)/(range.max-range.min),0,1);
  // Native shirt atlas outline: full sleeve width above the armpit, then
  // narrower torso panels. Stay inside the fabric, not the black cut-outs.
  const half=y<.138?.242:y<.168?.242-(y-.138)/.03*.108:.134;
  const x=clamp((u-(min+max)/2)/((max-min)/2),-1,1),center=front?.25:.75;
  part.vertices[i][6]=center+(front?x:-x)*half;
  part.vertices[i][7]=y;
 }
};
