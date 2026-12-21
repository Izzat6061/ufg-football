// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Offline, deterministic cosine-hemisphere AO. No runtime rays, shadow maps,
// extra samplers or draw calls. UV.z is unused by the stadium's 2D materials.
const fs=require('fs');
const add=(a,b)=>a.map((x,i)=>x+b[i]),sub=(a,b)=>a.map((x,i)=>x-b[i]),mul=(a,s)=>a.map(x=>x*s);
const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const norm=a=>mul(a,1/Math.max(1e-12,Math.sqrt(dot(a,a))));
function parse(text){return text.split(/(?=\*GEOMOBJECT \{)/).map((raw,index)=>{
 if(!index)return {raw};
 const vertices=[],faces=[],uv=[],tf=[],normals=[];
 for(const m of raw.matchAll(/\*MESH_VERTEX\s+(\d+)\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)/g))vertices[+m[1]]=m.slice(2).map(Number);
 for(const m of raw.matchAll(/\*MESH_FACE\s+(\d+):\s+A:\s*(\d+)\s+B:\s*(\d+)\s+C:\s*(\d+)/g))faces[+m[1]]=m.slice(2).map(Number);
 for(const m of raw.matchAll(/\*MESH_TVERT\s+(\d+)\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)/g))uv[+m[1]]=m.slice(2).map(Number);
 for(const m of raw.matchAll(/\*MESH_TFACE\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)/g))tf[+m[1]]=m.slice(2).map(Number);
 for(const m of raw.matchAll(/\*MESH_FACENORMAL\s+(\d+)\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)/g))normals[+m[1]]=m.slice(2).map(Number);
 return {raw,name:raw.match(/\*NODE_NAME "([^"]+)"/)[1],material:+raw.match(/\*MATERIAL_REF (\d+)/)[1],vertices,faces,uv,tf,normals};
});}
function triangle(a,b,c){const e1=sub(b,a),e2=sub(c,a);return {a,e1,e2,min:[0,1,2].map(i=>Math.min(a[i],b[i],c[i])),max:[0,1,2].map(i=>Math.max(a[i],b[i],c[i]))};}
function bvh(tris){
 const min=[0,1,2].map(i=>Math.min(...tris.map(t=>t.min[i]))),max=[0,1,2].map(i=>Math.max(...tris.map(t=>t.max[i])));
 if(tris.length<=8)return {min,max,tris};
 const axis=[0,1,2].sort((a,b)=>(max[b]-min[b])-(max[a]-min[a]))[0];
 tris.sort((a,b)=>(a.min[axis]+a.max[axis])-(b.min[axis]+b.max[axis]));const mid=tris.length>>1;
 return {min,max,left:bvh(tris.slice(0,mid)),right:bvh(tris.slice(mid))};
}
function hitTriangle(t,o,d,radius){
 const p=cross(d,t.e2),det=dot(t.e1,p);if(Math.abs(det)<1e-9)return false;
 const inverse=1/det,s=sub(o,t.a),u=dot(s,p)*inverse;if(u<0||u>1)return false;
 const q=cross(s,t.e1),v=dot(d,q)*inverse;if(v<0||u+v>1)return false;
 const distance=dot(t.e2,q)*inverse;return distance>.004&&distance<radius;
}
function hit(node,o,d,radius){
 let lo=0,hi=radius;
 for(let i=0;i<3;i++){
  if(Math.abs(d[i])<1e-9){if(o[i]<node.min[i]||o[i]>node.max[i])return false;continue;}
  const a=(node.min[i]-o[i])/d[i],b=(node.max[i]-o[i])/d[i];lo=Math.max(lo,Math.min(a,b));hi=Math.min(hi,Math.max(a,b));if(lo>hi)return false;
 }
 return node.tris?node.tris.some(t=>hitTriangle(t,o,d,radius)):hit(node.left,o,d,radius)||hit(node.right,o,d,radius);
}
function aoAt(tree,point,normal,samples=64){
 const n=norm(normal),t=norm(cross(Math.abs(n[2])<.9?[0,0,1]:[0,1,0],n)),b=cross(n,t);
 const origin=add(point,mul(n,.015));let blocked=0;
 for(let i=0;i<samples;i++){
  const u=(i+.5)/samples,angle=i*2.399963229728653,r=Math.sqrt(u);
  const d=add(add(mul(t,r*Math.cos(angle)),mul(b,r*Math.sin(angle))),mul(n,Math.sqrt(1-u)));
  if(hit(tree,origin,d,1.8))blocked++;
 }
 return Math.max(.45,1-.68*blocked/samples);
}
function bake(input,output){
 if(input===output)throw Error('Bake to a separate output; review before replacing the asset.');
 const blocks=parse(fs.readFileSync(input,'utf8')),triangles=[];
 for(const block of blocks.slice(1))if(block.material!==30)
  for(const f of block.faces)triangles.push(triangle(...f.map(i=>block.vertices[i])));
 const tree=bvh(triangles);let values=[],nodes=0;
 for(const block of blocks.slice(1)){
  if(!/^tribune0[12]$/.test(block.name)||block.material!==1)continue;
  const tv=[],tf=[];
  for(let f=0;f<block.faces.length;f++){
   const vertices=block.faces[f].map(i=>block.vertices[i]),center=mul(vertices.reduce(add,[0,0,0]),1/3);
   const normal=block.normals[f]||norm(cross(sub(vertices[1],vertices[0]),sub(vertices[2],vertices[0])));
   const indices=[];
   for(let c=0;c<3;c++){
    const vertex=vertices[c],toward=sub(center,vertex),length=Math.sqrt(dot(toward,toward));
    const point=add(vertex,mul(toward,Math.min(.025/Math.max(length,1e-9),.05)));
    const ao=aoAt(tree,point,normal);values.push(ao);
    const source=block.uv[block.tf[f][c]];indices.push(tv.length);
    tv.push([source[0],source[1],-102+ao]);
   }
   tf.push(indices);
  }
  block.raw=block.raw.replace(/\*MESH_NUMTVERTEX\s+\d+/,'*MESH_NUMTVERTEX '+tv.length)
   .replace(/\*MESH_TVERTLIST \{[\s\S]*?\}/,'*MESH_TVERTLIST {\n'+tv.map((v,i)=>'\t\t\t*MESH_TVERT '+i+'\t'+v.map(x=>x.toFixed(6)).join('\t')).join('\n')+'\n\t\t}')
   .replace(/\*MESH_TFACELIST \{[\s\S]*?\}/,'*MESH_TFACELIST {\n'+tf.map((v,i)=>'\t\t\t*MESH_TFACE '+i+'\t'+v.join('\t')).join('\n')+'\n\t\t}');
  nodes++;
 }
 if(nodes!==2)throw Error('Expected two exact static concrete tribunes.');
 fs.writeFileSync(output,blocks.map(b=>b.raw).join(''));
 const result={nodes,corners:values.length,occluderTriangles:triangles.length,raysPerCorner:64,min:Math.min(...values),max:Math.max(...values),mean:values.reduce((a,b)=>a+b,0)/values.length};
 console.log(JSON.stringify(result));return result;
}
module.exports={parse,triangle,bvh,aoAt,bake};
if(require.main===module){if(process.argv.length<4)throw Error('Usage: node bake_stadium_ao.js input.ase reviewed-output.ase');bake(process.argv[2],process.argv[3]);}
