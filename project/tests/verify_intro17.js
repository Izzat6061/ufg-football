// UFG_MODIFIED_NOTICE: Test current production intro and actual stadium triangles, 2026-11-17.
const fs=require('fs'),p=require('path'),cp=require('child_process'),root=p.resolve(__dirname,'../..'),src=p.join(root,'upstream/League-Soccer-master/src'),out=p.join(root,'project/verification/host');fs.mkdirSync(out,{recursive:true});
const exe=p.join(out,'intro17.exe'),math=fs.readdirSync(p.join(src,'base/math')).filter(f=>f.endsWith('.cpp')).map(f=>p.join(src,'base/math',f));
cp.execFileSync(process.argv[2],['c++','-std=c++17','-O2','-Wno-ignored-attributes','-include',p.join(__dirname,'UFGHostCompat.hpp'),'-I'+src,'-I'+p.join(root,'deps/boost'),'-I'+p.join(root,'deps/include'),'-I'+p.join(root,'deps/SDL2/include'),p.join(__dirname,'UFGMatchIntro17Test.cpp'),...math,'-o',exe],{stdio:'inherit'});
cp.execFileSync(exe,[],{stdio:'inherit'});const frames=JSON.parse(cp.execFileSync(exe,['--frames'],{encoding:'utf8'}));fs.writeFileSync(p.join(out,'intro17_frames.json'),JSON.stringify(frames));
const {hits}=require('./verify_camera_geometry');let rays=0;for(const f of frames)for(const target of [f.focus,[0,0,.11],[-6,0,1.8],[6,0,1.8]]){const h=hits(f.eye,target);if(h.length)throw Error('Intro stadium obstruction '+f.t+' '+h.slice(0,4));rays++;}
console.log(`PASS ${rays} intro sight lines against shipped stadium triangles; no stadium/roof/board hiding.`);
