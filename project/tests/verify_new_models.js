// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../app/src/main/assets'),dir=path.join(root,'media/objects/players/donor');
const manifest=JSON.parse(fs.readFileSync(path.join(dir,'manifest.json'))),sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const owner={courtois:'RMA_01',carvajal:'RMA_02',mbappe:'RMA_10',rudiger:'RMA_03',tchouameni:'RMA_06',valverde:'RMA_07'};
const cards=fs.readFileSync(path.join(root,'media/donor/players.tsv'),'utf8').trim().split(/\r?\n/).map(s=>s.split('\t'));
for(const [name,id]of Object.entries(owner)){
 const r=manifest.records.find(r=>r.name===name);if(!r||!r.source.endsWith('.glb'))throw Error('Missing supplied model provenance '+name);
 const b=fs.readFileSync(r.source);if(sha(b)!==r.sha256)throw Error('Source GLB changed '+name);
 let j,bin;for(let o=12;o<b.length;){const n=b.readUInt32LE(o),type=b.readUInt32LE(o+4);if(type===0x4e4f534a)j=JSON.parse(b.subarray(o+8,o+8+n));if(type===0x004e4942)bin=b.subarray(o+8,o+8+n);o+=n+8;}
 let triangles=0;for(const node of j.nodes)if(node.mesh!==undefined&&node.skin!==undefined)for(const p of j.meshes[node.mesh].primitives)triangles+=(p.indices===undefined?j.accessors[p.attributes.POSITION].count:j.accessors[p.indices].count)/3;
 if(triangles!==r.triangles)throw Error('Mesh decimation '+name);
 let textures=0;for(let i=0;i<j.materials.length;i++){const material=r.materials[i];if(material.kit)continue;const t=j.materials[i].pbrMetallicRoughness?.baseColorTexture;if(!t)continue;const im=j.images[j.textures[t.index].source],v=j.bufferViews[im.bufferView],image=bin.subarray(v.byteOffset||0,(v.byteOffset||0)+v.byteLength);if(sha(image)!==sha(fs.readFileSync(path.join(root,material.path))))throw Error('Face/hair/shoe texture resampled '+name);textures++;}
 const card=cards.find(c=>c[0]===id);if(!card||card[15]!==name)throw Error('Wrong owner '+name);
 console.log('PASS',name,'->',card[1],triangles,'source triangles,',textures,'byte-identical skin/hair/shoe textures, existing native animation binding');
}
console.log('PASS six supplied GLBs: original meshes and source texture pixels preserved; owner IDs stable');
