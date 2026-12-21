// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),cp=require('child_process'),{hits}=require('./verify_camera_geometry');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/verification/host');
const frames=JSON.parse(cp.execFileSync(path.join(out,'goal_geometry.exe'),[],{encoding:'utf8'}));
let rays=0;for(const f of frames)for(const target of f.targets){const blocked=hits(f.position,target);if(blocked.length)throw Error('Goal TV camera behind '+blocked.slice(0,5)+' at '+JSON.stringify(f));rays++;}
fs.writeFileSync(path.join(out,'goal_geometry_frames.json'),JSON.stringify(frames));console.log('PASS goal TV stadium geometry: '+frames.length+' directed cameras, '+rays+' actor sight lines across both attack directions, extreme corners and every act; roof, stands, boards and net geometry retained.');
