// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Offline conversion only. No Unity runtime or glTF importer is added to Android.
const fs=require('fs'),path=require('path'),zlib=require('zlib'),crypto=require('crypto');
const donor=process.argv[2],output=process.argv[3];
if(!donor||!output)throw Error('Usage: node import_donor_players.js DONOR_ROOT OUTPUT_FOLDER');
fs.mkdirSync(output,{recursive:true});
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),mul=(a,s)=>a.map(v=>v*s);
const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const length=a=>Math.hypot(...a),norm=a=>length(a)>1e-10?mul(a,1/length(a)):[0,0,1];
const identity=()=>[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];
function mm(a,b){let m=Array(16).fill(0);for(let c=0;c<4;c++)for(let r=0;r<4;r++)for(let k=0;k<4;k++)m[c*4+r]+=a[k*4+r]*b[c*4+k];return m;}
function point(m,p,w=1){return [0,1,2].map(r=>m[r]*p[0]+m[4+r]*p[1]+m[8+r]*p[2]+m[12+r]*w);}
function trs(n){if(n.matrix)return n.matrix;let [x,y,z,w]=n.rotation||[0,0,0,1],s=n.scale||[1,1,1],t=n.translation||[0,0,0];return [(1-2*y*y-2*z*z)*s[0],(2*x*y+2*z*w)*s[0],(2*x*z-2*y*w)*s[0],0,(2*x*y-2*z*w)*s[1],(1-2*x*x-2*z*z)*s[1],(2*y*z+2*x*w)*s[1],0,(2*x*z+2*y*w)*s[2],(2*y*z-2*x*w)*s[2],(1-2*x*x-2*y*y)*s[2],0,...t,1];}
const native=p=>[p[0],-p[2],p[1]];
function rotateBetween(v,from,to){const a=norm(from),b=norm(to),c=Math.max(-1,Math.min(1,dot(a,b)));if(c>1-1e-12)return v;
 if(c<-.999999){const axis=norm(cross(a,Math.abs(a[0])<.8?[1,0,0]:[0,1,0]));return sub(mul(axis,2*dot(axis,v)),v);}
 const axis=cross(a,b),q=add(v,cross(axis,v));return add(q,mul(cross(axis,cross(axis,v)),1/(1+c)));}
const anchors=[[0,0,.96],[0,0,1.11],[0,-.03,1.61],[.16,-.01,1.59],[.15,-.01,1.26],[-.16,-.01,1.59],[-.15,-.01,1.26],[.087,0,.95],[.087,0,.53],[.087,-.04,.09],[-.087,0,.95],[-.087,0,.53],[-.087,-.04,.09]];
const names=['Hips','Spine','Neck','LeftArm','LeftForeArm','RightArm','RightForeArm','LeftUpLeg','LeftLeg','LeftFoot','RightUpLeg','RightLeg','RightFoot'];
const ends=[null,'Neck','Head','LeftForeArm','LeftHand','RightForeArm','RightHand','LeftLeg','LeftFoot','LeftToeBase','RightLeg','RightFoot','RightToeBase'];
const clean=n=>(n||'').replace(/^mixamorig:?/i,'').replace(/[ _:.]/g,'').toLowerCase();
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
function readGLB(file){const raw=fs.readFileSync(file);if(raw.readUInt32LE(0)!==0x46546c67||raw.readUInt32LE(4)!==2)throw Error('Not GLB2 '+file);
 let json,bin;for(let o=12;o<raw.length;){const n=raw.readUInt32LE(o),type=raw.readUInt32LE(o+4);if(type===0x4e4f534a)json=JSON.parse(raw.subarray(o+8,o+8+n).toString());if(type===0x004e4942)bin=raw.subarray(o+8,o+8+n);o+=8+n;}
 if(!json||!bin||json.extensionsRequired?.length)throw Error('Unsupported GLB '+file);
 const count={SCALAR:1,VEC2:2,VEC3:3,VEC4:4,MAT4:16},size={5120:1,5121:1,5122:2,5123:2,5125:4,5126:4};
 function accessor(index){const a=json.accessors[index],view=json.bufferViews[a.bufferView],n=count[a.type],s=size[a.componentType],stride=view.byteStride||n*s,start=(view.byteOffset||0)+(a.byteOffset||0);if(a.sparse)throw Error('Sparse accessor');
  const out=[];for(let i=0;i<a.count;i++){const row=[];for(let k=0;k<n;k++){const p=start+i*stride+k*s;let v=a.componentType===5126?bin.readFloatLE(p):a.componentType===5125?bin.readUInt32LE(p):a.componentType===5123?bin.readUInt16LE(p):a.componentType===5121?bin.readUInt8(p):a.componentType===5122?bin.readInt16LE(p):bin.readInt8(p);if(a.normalized&&a.componentType!==5126)v/=a.componentType===5121?255:a.componentType===5123?65535:a.componentType===5120?127:32767;row.push(v);}out.push(row);}return out;}
 const parent=Array(json.nodes.length).fill(-1),world=[];json.nodes.forEach((n,i)=>(n.children||[]).forEach(c=>parent[c]=i));
 const matrix=i=>world[i]||(world[i]=parent[i]<0?trs(json.nodes[i]):mm(matrix(parent[i]),trs(json.nodes[i])));
 json.nodes.forEach((n,i)=>matrix(i));return {raw,json,bin,accessor,parent,world};
}
function pngSolid(rgba){const crc=b=>{let c=0xffffffff;for(const v of b){c^=v;for(let i=0;i<8;i++)c=c&1?(c>>>1)^0xedb88320:c>>>1;}return(c^0xffffffff)>>>0;};
 const chunk=(type,b)=>{const t=Buffer.from(type),o=Buffer.alloc(b.length+12);o.writeUInt32BE(b.length);t.copy(o,4);b.copy(o,8);o.writeUInt32BE(crc(Buffer.concat([t,b])),8+b.length);return o;};
 const h=Buffer.alloc(13);h.writeUInt32BE(1,0);h.writeUInt32BE(1,4);h[8]=8;h[9]=6;return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',h),chunk('IDAT',zlib.deflateSync(Buffer.from([0,...rgba]))),chunk('IEND',Buffer.alloc(0))]);}
const records=[];
const external=process.argv[4]?JSON.parse(fs.readFileSync(process.argv[4],'utf8')):null;
const inputs=external?Object.entries(external).map(([name,value])=>({name,...(typeof value==='string'?{file:value}:value)})):fs.readdirSync(path.join(donor,'Assets/Resources')).filter(n=>n.endsWith('.bytes')).map(file=>({name:path.basename(file,'.bytes'),file:path.join(donor,'Assets/Resources',file)}));
for(const input of inputs){
 const {name,file}=input;if(!/^[a-zA-Z0-9_]+$/.test(name))throw Error('Unsafe model key');const g=readGLB(file),{json:j}=g;
 if(input.preserveBodyShape)j.asset.extras={...j.asset.extras,ufgPreserveBodyShape:true};
 if(!j.skins?.length)continue;
 const byName=new Map(j.nodes.map((n,i)=>[clean(n.name),i]));
 const primary=names.map(n=>byName.get(clean(n)));if(primary.some(i=>i===undefined))throw Error('Incomplete football rig '+name);
 const donorPos=primary.map(i=>native(point(g.world[i],[0,0,0])));
 const endpoint=ends.map(n=>n&&byName.has(clean(n))?native(point(g.world[byName.get(clean(n))],[0,0,0])):null);
 function category(index){let i=index;while(i>=0){const n=clean(j.nodes[i].name),known=names.findIndex(x=>clean(x)===n);if(known>=0)return known;
   if(n==='head')return 2;if(/^spine\d*$/.test(n))return 1;if(/leftshoulder|rightshoulder/.test(n))return 1;i=g.parent[i];}return 0;}
 const categories=j.nodes.map((n,i)=>category(i));
 const sourceVerts=[];for(let ni=0;ni<j.nodes.length;ni++){const n=j.nodes[ni];if(n.mesh===undefined||n.skin===undefined)continue;for(const p of j.meshes[n.mesh].primitives)for(const v of g.accessor(p.attributes.POSITION))sourceVerts.push(native(point(g.world[ni],v)));}
 const top=Math.max(...sourceVerts.map(v=>v[2])),bottom=Math.min(...sourceVerts.map(v=>v[2])),globalScale=1.92/(top-bottom);
 const preserveBody=j.asset.extras?.ufgPreserveBodyShape===true;
 const placeSource=v=>add(anchors[0],mul(sub(v,donorPos[0]),globalScale));
 const targets=anchors.map(a=>[...a]);
 if(preserveBody){
  // Preserve one rigid torso/head shape; attach each limb at the same mapped
  // source joint. Independent torso/shoulder scales tear garment seams.
  for(const c of [0,1,2,3,5,7,10])targets[c]=placeSource(donorPos[c]);
  for(const [child,parent]of [[4,3],[6,5],[8,7],[9,8],[11,10],[12,11]])targets[child]=add(targets[parent],sub(anchors[child],anchors[parent]));
 }
 const transforms=primary.map((n,c)=>{let from=[0,0,1],to=[0,0,1],scale=globalScale;
   if(endpoint[c]&&!(preserveBody&&c<=2)&&!(c===2&&j.asset.extras?.ufgPreserveHeadAxis)){from=sub(endpoint[c],donorPos[c]);let targetEnd=c===1?targets[2]:c===2?add(targets[2],[0,0,.18]):c===3?targets[4]:c===4?add(targets[4],[0,0,-.30]):c===5?targets[6]:c===6?add(targets[6],[0,0,-.30]):c===7?targets[8]:c===8?targets[9]:c===9?add(targets[9],[0,-.16,-.035]):c===10?targets[11]:c===11?targets[12]:add(targets[12],[0,-.16,-.035]);to=sub(targetEnd,targets[c]);if(c!==2&&c!==9&&c!==12)scale=length(to)/length(from);}
   return {from,to,scale};});
 let attachmentError=0;
 if(preserveBody)for(const [parent,child]of [[1,2],[1,3],[1,5],[0,7],[0,10],[3,4],[5,6],[7,8],[8,9],[10,11],[11,12]]){
  const apply=c=>add(targets[c],mul(rotateBetween(sub(donorPos[child],donorPos[c]),transforms[c].from,transforms[c].to),transforms[c].scale));
  attachmentError=Math.max(attachmentError,length(sub(apply(parent),apply(child))));
 }
 if(attachmentError>1e-6)throw Error('Discontinuous shoulder/hip bind '+name+' '+attachmentError);
 const weights=[],parts=[],materials=[];
 for(let mi=0;mi<(j.materials||[]).length;mi++){
  const mat=j.materials[mi],pbr=mat.pbrMetallicRoughness||{},clubAtlas=mat.extras?.ufgClubAtlas===true||(input.clubUniform&&/look|outfit|uniform|shirt/i.test(mat.name||'')),kit=clubAtlas||/look|outfit|uniform|shirt/i.test(mat.name||'');let bytes,ext='png';
  if(clubAtlas)bytes=fs.readFileSync(path.resolve(__dirname,'../app/src/main/assets/media/objects/players/textures/kit_template.png'));
  else if(kit&&fs.existsSync(path.join(donor,'Assets/Resources/Kits/UFG_KitNeutral.png')))bytes=fs.readFileSync(path.join(donor,'Assets/Resources/Kits/UFG_KitNeutral.png'));
  else if(pbr.baseColorTexture){const texture=j.textures[pbr.baseColorTexture.index],im=j.images[texture.source],view=j.bufferViews[im.bufferView];bytes=g.bin.subarray(view.byteOffset||0,(view.byteOffset||0)+view.byteLength);ext=im.mimeType==='image/jpeg'?'jpg':'png';}
  else bytes=pngSolid((pbr.baseColorFactor||[1,1,1,1]).map(v=>Math.round(v*255)));
  const image=`donor_${name}_${clubAtlas?'clubkit':kit?'kit':'skin'}_${mi}.${ext}`;fs.writeFileSync(path.join(output,image),bytes);materials.push({path:'media/objects/players/donor/'+image,kit,name:mat.name||'',...(clubAtlas?{clubAtlas:true,garment:input.clubUniform?'media_uniform':mat.extras.ufgGarment}:{})});
 }
 for(let ni=0;ni<j.nodes.length;ni++){
  const node=j.nodes[ni];if(node.mesh===undefined||node.skin===undefined)continue;const skin=j.skins[node.skin];
  for(const p of j.meshes[node.mesh].primitives){
   if(p.mode!==undefined&&p.mode!==4)throw Error('Non-triangle primitive');
   const pos=g.accessor(p.attributes.POSITION),normal=g.accessor(p.attributes.NORMAL),uv=g.accessor(p.attributes.TEXCOORD_0),joints=g.accessor(p.attributes.JOINTS_0),w=g.accessor(p.attributes.WEIGHTS_0),indices=p.indices===undefined?pos.map((v,i)=>i):g.accessor(p.indices).flat();
   const vertices=[];
   for(let v=0;v<pos.length;v++){
    const original=native(point(g.world[ni],pos[v])),originalNormal=norm(native(point(g.world[ni],normal[v],0))),merged=new Map();
    for(let k=0;k<w[v].length;k++){const c=categories[skin.joints[joints[v][k]]];if(w[v][k]>0)merged.set(c,(merged.get(c)||0)+w[v][k]);}
    const influences=[...merged].sort((a,b)=>b[1]-a[1]).slice(0,3),sum=influences.reduce((s,a)=>s+a[1],0);let vertex=[0,0,0],n=[0,0,0];
    if(!(sum>.1))throw Error('Unweighted vertex '+name);
    for(const [c,rawWeight]of influences){const weight=rawWeight/sum,t=transforms[c];vertex=add(vertex,mul(add(targets[c],mul(rotateBetween(sub(original,donorPos[c]),t.from,t.to),t.scale)),weight));n=add(n,mul(rotateBetween(originalNormal,t.from,t.to),weight));}
    if(preserveBody&&j.asset.extras?.ufgRigidHeadMaterials?.includes(p.material)){vertex=placeSource(original);n=originalNormal;}
    vertex=vertex.map(Math.fround);n=norm(n);const packed=[0,0,0];influences.forEach(([c,weight],i)=>packed[i]=Math.fround(c*10+weight/sum*9));weights.push([...vertex,...packed]);vertices.push([...vertex,...n,...uv[v]]);
   }
   if(vertices.flat().some(v=>!Number.isFinite(v))||indices.some(i=>i<0||i>=vertices.length))throw Error('Invalid converted geometry '+name);
   parts.push({material:materials[p.material||0],vertices,indices});
  }
 }
 if(input.clubUniform)require('./media_uniform_uv')(parts,weights);
 if(materials.some(m=>m.clubAtlas))require('./club_kit_uv')(parts,weights,path.resolve(__dirname,'../app/src/main/assets'));
 if(input.clubUniform)require('./media_uniform_uv').merge(parts,weights);
 const chunks=[],u=n=>{const b=Buffer.alloc(4);b.writeUInt32LE(n);chunks.push(b);},f=values=>{const b=Buffer.alloc(values.length*4);values.forEach((v,i)=>b.writeFloatLE(v,i*4));chunks.push(b);};
 chunks.push(Buffer.from('UFGDNR2\0'));u(parts.length);u(weights.length);for(const w of weights)f(w);
 for(const p of parts){const image=Buffer.from(p.material.path);u(image.length);chunks.push(image);u(p.material.kit?1:0);u(p.vertices.length);u(p.indices.length);for(const v of p.vertices)f(v);for(const index of p.indices)u(index);}
 for(const bind of targets)f(bind); // Model-specific pivots used only by the render palette.
 const binary=Buffer.concat(chunks);fs.writeFileSync(path.join(output,name+'.ufgp'),binary);
 records.push({name,source:file,sha256:sha(g.raw),vertices:parts.reduce((n,p)=>n+p.vertices.length,0),triangles:parts.reduce((n,p)=>n+p.indices.length/3,0),materials,bytes:binary.length,bounds:{sourceHeight:top-bottom},rig:names,...(preserveBody?{retarget:{preserveSourceBodyShape:true,attachmentErrorMax:attachmentError,visualBindPositions:targets,upperPaletteUsesModelPivots:true}}:{})});
 console.log(`Converted ${name}: ${records.at(-1).vertices} vertices, ${records.at(-1).triangles} triangles; native 13-joint bind`);
}
const manifestPath=path.join(output,'manifest.json');
const retained=external&&fs.existsSync(manifestPath)?JSON.parse(fs.readFileSync(manifestPath,'utf8')).records.filter(r=>!records.some(n=>n.name===r.name)):[];
fs.writeFileSync(manifestPath,JSON.stringify({schema:2,records:[...retained,...records]},null,2));
console.log('PASS: '+records.length+' donor football GLBs converted with source hashes; animation assets unchanged');
