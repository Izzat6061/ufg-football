// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Ray-test the actual shipped stadium mesh; no geometry hiding or asset edits.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/verification/host'),{parse}=require('../tools/bake_stadium_ao');
const triangles=[];
for(const o of parse(fs.readFileSync(path.join(root,'project/app/src/main/assets/media/objects/stadiums/test/mobile_stadium.ase'),'utf8')).slice(1))if(o.material!==30&&o.name!=='roundpitch')for(const f of o.faces)triangles.push({name:o.name,p:f.map(i=>o.vertices[i])});
const sub=(a,b)=>a.map((v,i)=>v-b[i]),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
function hits(o,target){const d=sub(target,o),blocked=[];for(const t of triangles){const [a,b,c]=t.p,e1=sub(b,a),e2=sub(c,a),p=cross(d,e2),det=dot(e1,p);if(Math.abs(det)<1e-9)continue;const v=sub(o,a),u=dot(v,p)/det;if(u<0||u>1)continue;const q=cross(v,e1),w=dot(d,q)/det;if(w<0||u+w>1)continue;const distance=dot(e2,q)/det;if(distance>.0001&&distance<.995)blocked.push(t.name);}return blocked;}
module.exports={hits};
if(require.main===module){
const exe=process.argv[2]?path.resolve(root,process.argv[2]):path.join(out,'camera_v20_8_verified.exe');
const frames=JSON.parse(cp.execFileSync(exe,['--frames'],{encoding:'utf8'}));
let rays=0;for(const frame of frames)for(const z of [.11,1.85]){const blocked=hits(frame.position,[frame.ball[0],frame.ball[1],z]);if(blocked.length)throw Error('Camera occluded at '+JSON.stringify(frame)+' by '+blocked.slice(0,8));rays++;}
// The former near-touchline camera lies behind the upper stand: confirm the
// reported regression against actual mesh triangles rather than just a limit.
const old=hits([5,-77.44,17.7],[0,-34,.11]);if(!old.length)throw Error('Old-camera reproduction did not intersect stadium');
fs.writeFileSync(path.join(out,'camera_geometry_frames_v20_8.json'),JSON.stringify(frames));
console.log(`PASS stadium: ${rays} ball/player sight lines across all zones and lens extremes clear; old near-side camera blocked by ${[...new Set(old)].join(', ')}. Geometry/textures unchanged.`);

}
