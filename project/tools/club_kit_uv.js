// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Offline nearest-surface UV transfer from the game's own kit template.
// Only clothing UVs change; source triangles, positions, normals and skin stay intact.
const fs=require('fs'),path=require('path');
const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),mul=(a,s)=>a.map(v=>v*s);
const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const norm=a=>mul(a,1/(Math.hypot(...a)||1));
const qm=(a,b)=>[a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1],a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3],a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]];
const rotate=(v,q)=>add(v,add(mul(cross(q.slice(0,3),v),2*q[3]),mul(cross(q.slice(0,3),cross(q.slice(0,3),v)),2)));
const anchors=[[0,0,.96],[0,0,1.11],[0,-.03,1.61],[.16,-.01,1.59],[.15,-.01,1.26],[-.16,-.01,1.59],[-.15,-.01,1.26],[.087,0,.95],[.087,0,.53],[.087,-.04,.09],[-.087,0,.95],[-.087,0,.53],[-.087,-.04,.09]];
const parents=[-1,0,1,1,3,1,5,0,7,8,0,10,11],names=['body','middle','neck','left_shoulder','left_elbow','right_shoulder','right_elbow','left_thigh','left_knee','left_ankle','right_thigh','right_knee','right_ankle'];
function reference(assets){
 const rows=new Map(fs.readFileSync(path.join(assets,'media/animations/base.anim.util'),'utf8').split(/\r?\n/).map(s=>s.split(',').map(s=>s.trim())).map(a=>[a[0],a.slice(2,6).map(Number)]));
 const q=[],p=[];for(let i=0;i<13;i++){const parent=parents[i],local=rows.get(names[i]);q[i]=norm(parent<0?local:qm(q[parent],local));p[i]=parent<0?anchors[i]:add(p[parent],rotate(sub(anchors[i],anchors[parent]),q[parent]));}
 const inverse=(v,w)=>{let out=[0,0,0],sum=0;for(const value of w){const id=Math.floor(value/10),weight=(value-id*10)/9;if(weight<=0)continue;out=add(out,mul(add(rotate(sub(v,p[id]),[-q[id][0],-q[id][1],-q[id][2],q[id][3]]),anchors[id]),weight));sum+=weight;}return mul(out,1/sum);};
 const text=fs.readFileSync(path.join(assets,'media/objects/players/models/fullbody.ase'),'utf8'),triangles=[];
 for(const chunk of text.split('*GEOMOBJECT {').slice(1)){
  if(!/\*MATERIAL_REF\s+7\b/.test(chunk))continue;
  const v=[],uv=[],faces=[],tf=[],colors=[],cf=[];
  for(const line of chunk.split(/\r?\n/)){const t=line.trim().split(/\s+/);const id=Number(t[1]);switch(t[0]){
   case '*MESH_VERTEX':v[id]=t.slice(2,5).map(Number);break;
   case '*MESH_TVERT':uv[id]=[Number(t[2]),1-Number(t[3])];break;
   case '*MESH_FACE':faces[parseInt(t[1])]=[Number(t[3]),Number(t[5]),Number(t[7])];break;
   case '*MESH_TFACE':tf[id]=t.slice(2,5).map(Number);break;
   case '*MESH_VERTCOL':colors[id]=t.slice(2,5).map(x=>Math.round(Number(x)*255));break;
   case '*MESH_CFACE':cf[id]=t.slice(2,5).map(Number);break;
  }}
  for(let i=0;i<faces.length;i++){
   const vertices=faces[i].map((id,k)=>inverse(v[id],colors[cf[i][k]])),tex=tf[i].map(id=>uv[id]);
   const center=mul(vertices.reduce(add),1/3),normal=norm(cross(sub(vertices[1],vertices[0]),sub(vertices[2],vertices[0])));
   triangles.push({vertices,tex,center,normal,garment:chunk.includes('"sock_')?'socks':'shirt'});
  }
 }
 if(triangles.length!==270)throw Error('Unexpected native kit template triangle count '+triangles.length);
 return triangles;
}
// Closest point/barycentrics, including edge regions (no extrapolated atlas UVs).
function closest(p,[a,b,c]){
 const ab=sub(b,a),ac=sub(c,a),ap=sub(p,a),d1=dot(ab,ap),d2=dot(ac,ap);
 if(d1<=0&&d2<=0)return [1,0,0];
 const bp=sub(p,b),d3=dot(ab,bp),d4=dot(ac,bp);if(d3>=0&&d4<=d3)return [0,1,0];
 const vc=d1*d4-d3*d2;if(vc<=0&&d1>=0&&d3<=0){const v=d1/(d1-d3);return [1-v,v,0];}
 const cp=sub(p,c),d5=dot(ab,cp),d6=dot(ac,cp);if(d6>=0&&d5<=d6)return [0,0,1];
 const vb=d5*d2-d1*d6;if(vb<=0&&d2>=0&&d6<=0){const w=d2/(d2-d6);return [1-w,0,w];}
 const va=d3*d6-d5*d4;if(va<=0&&d4-d3>=0&&d5-d6>=0){const w=(d4-d3)/((d4-d3)+(d5-d6));return [0,1-w,w];}
 const inv=1/(va+vb+vc),v=vb*inv,w=vc*inv;return [1-v-w,v,w];
}
module.exports=function remap(parts,weights,assets){
 const ref=reference(assets),newWeights=[];let offset=0;
 for(const part of parts){
  const old=part.vertices,oldWeights=weights.slice(offset,offset+old.length);offset+=old.length;
  if(!part.material.clubAtlas){newWeights.push(...oldWeights);continue;}
  if(part.material.garment==='shirt'){require('./club_shirt_uv')(part);newWeights.push(...oldWeights);continue;}
  const candidates=ref.filter(t=>t.garment===(part.material.garment==='media_shirt'?'shirt':part.material.garment)),mapped=[],indices=[],cache=new Map();
  const shorts=part.material.garment==='shorts',low=Math.min(...old.map(v=>v[2])),high=Math.max(...old.map(v=>v[2])),width=Math.max(...old.map(v=>Math.abs(v[0])));
  if(!shorts&&!candidates.length)throw Error('Missing native garment chart');
  for(let at=0;at<part.indices.length;at+=3){
   const ids=part.indices.slice(at,at+3),center=mul(ids.map(i=>old[i].slice(0,3)).reduce(add),1/3),front=center[1]<0;
   for(const id of ids){const key=id+':'+front;if(cache.has(key)){indices.push(cache.get(key));continue;}
    const vertex=old[id],position=vertex.slice(0,3);let best=null,score=Infinity,uv;
    if(shorts){
     // The native atlas reserves two distinct lower panels for shorts. Native
     // legacy body topology shares shirt UVs there, so don't copy those UVs.
     const t=Math.max(0,Math.min(1,(position[0]/width+1)/2)),h=Math.max(0,Math.min(1,(position[2]-low)/(high-low)));
     uv=[front?.007+.257*t:.278+.257*(1-t),.577+.166*(1-h)];
    }else if(part.material.garment==='media_shirt'){
     // Continuous, metrically uniform torso chart: a circular badge remains
     // circular. Nearest legacy triangles fold these broader torso charts.
     const arm=oldWeights[id].slice(3).reduce((sum,value)=>{const bone=Math.floor(value/10);return sum+(bone>=3&&bone<=6?(value-bone*10)/9:0);},0);
     if(arm>.55)uv=[front?.03:.53,.04+Math.max(0,Math.min(.08,(high-position[2])*.12))];
     else uv=[Math.max(front?.008:.508,Math.min(front?.492:.992,(front?.25:.75)+(front?1:-1)*position[0]*.9)),Math.max(.008,Math.min(.55,.008+(high-position[2])*.9))];
    }else for(const t of candidates){
     // Keep the nearest opposing atlas side from leaking across a UV seam.
     if((t.center[1]<0)!==front&&Math.abs(center[1])>.015)continue;
     const bary=closest(position,t.vertices),point=t.vertices.reduce((s,v,i)=>add(s,mul(v,bary[i])),[0,0,0]);
     const delta=sub(point,position),distance=dot(delta,delta)+Math.max(0,-dot(vertex.slice(3,6),t.normal))*.01;
     if(distance<score){score=distance;best={t,bary};}
    }
    if(!shorts&&part.material.garment!=='media_shirt'){if(!best)throw Error('No native garment surface');uv=best.t.tex.reduce((s,v,i)=>add(s,mul(v,best.bary[i])),[0,0]);}
    if(uv.some(v=>!Number.isFinite(v)||v<0||v>1))throw Error('Invalid club kit UV');
    const index=mapped.length;cache.set(key,index);indices.push(index);mapped.push([...vertex.slice(0,6),...uv]);newWeights.push(oldWeights[id]);
   }
  }
  part.vertices=mapped;part.indices=indices;
 }
 weights.splice(0,weights.length,...newWeights);
};
module.exports.reference=reference;
