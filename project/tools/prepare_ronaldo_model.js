// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Offline FBX2glTF output normalization. Existing game skeleton/clips are untouched.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const [input,output]=process.argv.slice(2);
if(!input||!output)throw Error('Usage: node prepare_ronaldo_model.js INPUT.glb OUTPUT.glb');
const b=fs.readFileSync(input),j=JSON.parse(b.subarray(20,20+b.readUInt32LE(12)));
const binaryOffset=20+b.readUInt32LE(12),bin=b.subarray(binaryOffset+8,binaryOffset+8+b.readUInt32LE(binaryOffset));
const aliases={Pelvis:'Hips',Spine:'Spine',Spine1:'Spine1',Spine2:'Spine2',Spine4:'Spine3',Neck1:'Neck',Head1:'Head'};
for(const [side,word]of [['L','Left'],['R','Right']])for(const [from,to]of Object.entries({Clavicle:'Shoulder',UpperArm:'Arm',Forearm:'ForeArm',Hand:'Hand',Thigh:'UpLeg',Calf:'Leg',Foot:'Foot',Toe0:'ToeBase'}))aliases[side+'_'+from]=word+to;
for(const n of j.nodes)if(n.name?.startsWith('ValveBiped_Bip01_')){const old=n.name.slice('ValveBiped_Bip01_'.length);if(aliases[old])n.name=aliases[old];}
// Explicit source material identity: socks, shirt and shorts only, never skin/hair/boots.
for(const [index,part]of [[1,'socks'],[5,'shirt'],[7,'shorts']]){
 if(!j.materials[index]||j.materials[index].name!=={1:'texture_8',5:'texture_6',7:'texture_7'}[index])throw Error('Unexpected source clothing material');
 j.materials[index].name='uniform_'+part;
 j.materials[index].extras={...j.materials[index].extras,ufgClubAtlas:true,ufgGarment:part};
}
j.asset.extras={...j.asset.extras,ufgPreserveHeadAxis:true,ufgPreserveBodyShape:true,ufgRigidHeadMaterials:[0,2,6],ufgSourceGLBSHA256:crypto.createHash('sha256').update(b).digest('hex')};
const json=Buffer.from(JSON.stringify(j)),pad=(4-json.length%4)%4,jb=Buffer.concat([json,Buffer.alloc(pad,32)]),header=Buffer.alloc(20),bh=Buffer.alloc(8);
header.writeUInt32LE(0x46546c67);header.writeUInt32LE(2,4);header.writeUInt32LE(20+jb.length+8+bin.length,8);header.writeUInt32LE(jb.length,12);header.writeUInt32LE(0x4e4f534a,16);bh.writeUInt32LE(bin.length);bh.writeUInt32LE(0x004e4942,4);
fs.mkdirSync(path.dirname(output),{recursive:true});fs.writeFileSync(output,Buffer.concat([header,jb,bh,bin]));
console.log('PASS: ValveBiped bind names adapted; three garment slots marked; binary mesh and source image data unchanged.');
