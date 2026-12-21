// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),assets=path.join(root,'project/app/src/main/assets');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(ok,why)=>{if(!ok)throw Error(why);};
const sources=JSON.parse(fs.readFileSync(path.join(assets,'licenses/audio_sources.json')));
check(sources.length===9,'Nine attributed derived audio assets');
const kicks=[];
for(const record of sources){
 const b=fs.readFileSync(path.join(assets,record.file));check(sha(b)===record.sha256,'Audio hash '+record.file);
 check(b.toString('ascii',0,4)==='RIFF'&&b.toString('ascii',8,12)==='WAVE','RIFF WAV '+record.file);
 let fmt,data;for(let p=12;p+8<=b.length;){const id=b.toString('ascii',p,p+4),n=b.readUInt32LE(p+4);if(id==='fmt ')fmt=b.subarray(p+8,p+8+n);if(id==='data')data=b.subarray(p+8,p+8+n);p+=8+n+(n&1);}
 check(fmt&&data&&fmt.readUInt16LE(0)===1&&fmt.readUInt16LE(2)===1&&fmt.readUInt32LE(4)===44100&&fmt.readUInt16LE(14)===16,'Mono PCM16 44100Hz '+record.file);
 let peak=0,power=0,clipped=0;for(let p=0;p<data.length;p+=2){const v=data.readInt16LE(p);peak=Math.max(peak,Math.abs(v));power+=(v/32768)**2;if(Math.abs(v)>=32767)clipped++;}
 const rms=Math.sqrt(power/(data.length/2)),seconds=data.length/88200;
 check(peak>100&&rms>.0001,'Non-silent recording '+record.file);check(clipped===0,'No full-scale clipped samples '+record.file);
 if(record.file.includes('crowd')){check(seconds>26.9&&seconds<27.1,'27s crowd loop');check(Math.abs(data.readInt16LE(0)-data.readInt16LE(data.length-2))/32768<.08,'Quiet loop seam');check(record.author==='Gregor Quendel'&&record.licence==='CC-BY-4.0','Crowd attribution/license');}
 else check(record.author==='Joseph SARDIN'&&record.licence==='CC0-1.0','Kick/whistle attribution');
 if(/ballsound|kick_/.test(record.file))kicks.push(record.sha256);
 console.log(record.file+': '+seconds.toFixed(2)+' s, peak '+(peak/32768).toFixed(3)+', rms '+rms.toFixed(4)+', clipped '+clipped);
}
check(kicks.length===5&&new Set(kicks).size===5,'Five actually distinct recorded kicks');
const clubs=JSON.parse(fs.readFileSync(path.join(assets,'media/donor/clubs.json')));
check(clubs.clubs.length===50&&clubs.crests.length===50,'50 clubs/crests');
for(const crest of clubs.crests){check(sha(fs.readFileSync(path.join(assets,crest.path)))===crest.sha256,'Crest provenance hash '+crest.club);check(crest.rights.includes('does not supply a licence'),'Unresolved crest rights stated');}
check(sha(fs.readFileSync(path.join(assets,'licenses/Apache-2.0.txt')))===sha(fs.readFileSync(path.join(root,'upstream/League-Soccer-master/LICENSE'))),'Original Apache text retained exactly');
for(const f of ['MODIFICATIONS.md','NOTICE-UFG.md','THIRD_PARTY_ASSETS.md'])check(sha(fs.readFileSync(path.join(root,f)))===sha(fs.readFileSync(path.join(assets,'licenses',f))),'Packaged notice matches '+f);
const cpp=fs.readFileSync(path.join(root,'upstream/League-Soccer-master/src/main.cpp'),'utf8');
check(cpp.includes('config->GetInt("physics_frametime_ms", 10)')&&cpp.includes('TaskSequence("game", timeStep_ms, false)'),'100Hz non-skipping simulation independent of graphics FPS');
console.log('PASS distinct non-clipped audio/loops, authors/license hashes, 50 downloaded crests and original fixed-step scheduling');
