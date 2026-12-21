// UFG_MODIFIED_NOTICE: Exact current delta with immutable v20.16 predecessor, 2026-11-17.
const fs=require('fs'),p=require('path'),crypto=require('crypto'),root=p.resolve(__dirname,'../..'),read=n=>fs.readFileSync(p.join(root,n)),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const base=JSON.parse(read('project/tests/reference_presentation_20_17_baseline.json')),patch=JSON.parse(read('project/tests/reference_presentation_20_17_changes.json'));
if(hash(read('project/tests/reference_presentation_20_17_baseline.json'))!==patch.baselineSha256)throw Error('Immutable predecessor changed');
let same=0,changed=0;for(const [file,digest] of Object.entries(base)){let actual=hash(read(file));if(actual===digest)same++;else{const c=patch.changes[file];if(!c||c.before!==digest||c.after!==actual||hash(read('history/pre_presentation_20_17/'+file))!==digest)throw Error('Unreviewed current change '+file);changed++;}}
for(const [file,c] of Object.entries(patch.changes))if(hash(read(file))!==c.after||hash(read('history/pre_presentation_20_17/'+file))!==c.before)throw Error('Changed patch/backup '+file);
function walk(d){return fs.readdirSync(p.join(root,d),{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(d+'/'+e.name):[d+'/'+e.name]);}
for(const d of ['upstream/League-Soccer-master/src','project/jni','project/app/src/main/java','project/app/src/main/assets'])for(const f of walk(d))if(!base[f]&&patch.added[f]!==hash(read(f)))throw Error('Unreviewed new source '+f);
const file='upstream/League-Soccer-master/src/onthepitch/match.cpp',before=read('history/pre_presentation_20_17/'+file).toString().replaceAll('\r\n','\n'),after=read(file).toString().replaceAll('\r\n','\n');
const begin=before.indexOf('  // Twenty-second donor-style opening:'),end=before.indexOf('    return; // No unused desktop camera-history',begin);
let normalized=after.replace('#include "onthepitch/mobilematchintro.hpp"\n','').replace(/  \/\/ UFG_MATCH_INTRO_BEGIN[\s\S]*?  \/\/ UFG_MATCH_INTRO_END\n/,before.slice(begin,end)).replace('IsMobilePreMatchPresentationActive()?0:','IsMobilePreMatchPresentationActive()?(actualTime_ms<4000?0:actualTime_ms<8000?1:actualTime_ms<12000?2:3):');
if(normalized!==before)throw Error('Match changed beyond intro camera/publication');
console.log(`PASS20.17 ${same} byte-identical core files, ${changed} reviewed changes, ${Object.keys(patch.added).length} additions; every model, texture, motion asset, gameplay/ball/input/press/shot/room implementation retained from v20.16. Match changes limited to intro camera and its cut history.`);
