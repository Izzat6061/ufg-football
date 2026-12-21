// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
'use strict';
// Deterministic conversion of existing seats, without resampling donor art.
const fs=require('fs'),{parse}=require('./bake_stadium_ao');
const WIDTH=(4/6)/.5172,HEIGHT=2.2;
function convert(text){
 let count=0,panels=0;
 const result=parse(text).map(block=>{
  if(block.material!==30)return block.raw;
  panels++;
  const low=Math.min(...block.uv.map(v=>v[0])),high=Math.max(...block.uv.map(v=>v[0]));
  const a=block.vertices[0],b=block.vertices[1],length=Math.hypot(b[0]-a[0],b[1]-a[1]);
  const right=[(b[0]-a[0])/length,(b[1]-a[1])/length],normal=[right[1],-right[0],0];
  const verts=[],uvs=[],faces=[];
  for(let id=Math.round(low*6);id<Math.round(high*6);id++){
   const t=((id+.5)/6-low)/(high-low),center=[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,a[2]];
   const k=verts.length;
   for(const [u,v]of [[0,0],[1,0],[1,1],[0,1]]){
    verts.push([center[0]+right[0]*(u-.5)*WIDTH,center[1]+right[1]*(u-.5)*WIDTH,center[2]+v*HEIGHT]);
    uvs.push([u,v,id]);
   }
   faces.push([k+2,k+3,k],[k+2,k,k+1]);count++;
  }
  const vec=a=>a.map(v=>v.toFixed(6)).join(' '),lines=[];
  lines.push('*GEOMOBJECT {',` *NODE_NAME "${block.name}"`,' *NODE_TM {',`  *NODE_NAME "${block.name}"`,
   '  *INHERIT_POS 0 0 0','  *INHERIT_ROT 0 0 0','  *INHERIT_SCL 0 0 0',
   '  *TM_ROW0 1 0 0','  *TM_ROW1 0 1 0','  *TM_ROW2 0 0 1','  *TM_ROW3 0 0 0',
   '  *TM_POS 0 0 0','  *TM_ROTAXIS 0 0 1','  *TM_ROTANGLE 0','  *TM_SCALE 1 1 1',
   '  *TM_SCALEAXIS 0 0 0','  *TM_SCALEAXISANG 0',' }',' *MESH {','  *TIMEVALUE 0',
   `  *MESH_NUMVERTEX ${verts.length}`,`  *MESH_NUMFACES ${faces.length}`,'  *MESH_VERTEX_LIST {');
  verts.forEach((v,i)=>lines.push(`   *MESH_VERTEX ${i} ${vec(v)}`));lines.push('  }','  *MESH_FACE_LIST {');
  faces.forEach((f,i)=>lines.push(`   *MESH_FACE ${i}: A: ${f[0]} B: ${f[1]} C: ${f[2]} AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0`));
  lines.push('  }',`  *MESH_NUMTVERTEX ${uvs.length}`,'  *MESH_TVERTLIST {');
  uvs.forEach((v,i)=>lines.push(`   *MESH_TVERT ${i} ${vec(v)}`));lines.push('  }',`  *MESH_NUMTVFACES ${faces.length}`,'  *MESH_TFACELIST {');
  faces.forEach((f,i)=>lines.push(`   *MESH_TFACE ${i} ${f.join(' ')}`));lines.push('  }','  *MESH_NORMALS {');
  faces.forEach((f,i)=>{lines.push(`   *MESH_FACENORMAL ${i} ${vec(normal)}`);f.forEach(v=>lines.push(`    *MESH_VERTEXNORMAL ${v} ${vec(normal)}`));});
  lines.push('  }',' }',' *PROP_MOTIONBLUR 0',' *PROP_CASTSHADOW 0',' *PROP_RECVSHADOW 0',' *MATERIAL_REF 30','}');
  return lines.join('\n')+'\n';
 });
 return {text:result.join(''),count,panels,width:WIDTH};
}
module.exports={convert,WIDTH,HEIGHT};
if(require.main===module){
 const [input,output]=process.argv.slice(2);if(!output||input===output)throw Error('Use separate input/output paths');
 const r=convert(fs.readFileSync(input,'utf8'));fs.writeFileSync(output,r.text);
 console.log(`PASS converted ${r.panels} strips to ${r.count} whole-person cards, ${r.count*2} triangles; non-crowd geometry unchanged.`);
}
