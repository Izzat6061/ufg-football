// UFG_MODIFIED_NOTICE: 20.13 offline clothing charts for the supplied media-player models.
// Only clothing UVs and indexing change; face/skin/shape/normals and weights remain intact.
'use strict';
module.exports=function split(parts,weights){
 const output=[],ordered=[];let offset=0;
 for(const part of parts){
  const sourceWeights=weights.slice(offset,offset+part.vertices.length);offset+=part.vertices.length;
  if(part.material.garment!=='media_uniform'){output.push(part);ordered.push(...sourceWeights);continue;}
  for(const garment of ['media_shirt','shorts','socks']){
   const vertices=[],indices=[],cache=new Map(),mapped=[];
   for(let at=0;at<part.indices.length;at+=3){
    const ids=part.indices.slice(at,at+3),height=ids.reduce((sum,id)=>sum+part.vertices[id][2],0)/3;
    const region=height>=1.02?'media_shirt':height>=.48?'shorts':'socks';if(region!==garment)continue;
    for(const id of ids){if(!cache.has(id)){cache.set(id,vertices.length);vertices.push(part.vertices[id].slice());mapped.push(sourceWeights[id]);}indices.push(cache.get(id));}
   }
   if(indices.length){output.push({material:{...part.material,garment},vertices,indices});ordered.push(...mapped);}
  }
 }
 parts.splice(0,parts.length,...output);weights.splice(0,weights.length,...ordered);
};
module.exports.merge=function merge(parts,weights){
 const output=[],ordered=[],group=new Map();let offset=0;
 for(const part of parts){const w=weights.slice(offset,offset+part.vertices.length);offset+=part.vertices.length;
  if(!part.material.clubAtlas){output.push({...part,weights:w});continue;}
  const key=part.material.path;let result=group.get(key);
  if(!result){result={material:part.material,vertices:[],indices:[],weights:[]};group.set(key,result);output.push(result);}
  const start=result.vertices.length;result.vertices.push(...part.vertices);result.indices.push(...part.indices.map(i=>i+start));result.weights.push(...w);
 }
 for(const part of output){ordered.push(...part.weights);delete part.weights;}
 parts.splice(0,parts.length,...output);weights.splice(0,weights.length,...ordered);
};
