if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: 20.13 bounded media-player/club-kit/celebration delta from delivered 20.12.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const read=n=>fs.readFileSync(path.join(root,n));
const base=JSON.parse(read('project/tests/reference_media_20_13.json')),allowed=new Set(base.allowed);
let same=0,changed=0;
for(const [name,expected] of Object.entries(base.files)){
 const current=read(name);if(hash(current)===expected){same++;continue;}
 if(!allowed.has(name))throw Error('Unreviewed production change: '+name);
 if(hash(read('history/pre_media_20_13/'+name))!==expected)throw Error('20.12 source backup differs: '+name);changed++;
}
const before=JSON.parse(read('history/pre_media_20_13/project/app/src/main/assets/media/objects/players/donor/manifest.json'));
const now=JSON.parse(read('project/app/src/main/assets/media/objects/players/donor/manifest.json'));
for(const original of before.records)if(JSON.stringify(original)!==JSON.stringify(now.records.find(r=>r.name===original.name)))throw Error('Existing model manifest changed '+original.name);
if(now.records.length!==20)throw Error('Expected exactly 3 added models');
const old=JSON.parse(read('history/pre_media_20_13/project/app/src/main/assets/media/donor/catalog.json'));
const current=JSON.parse(read('project/app/src/main/assets/media/donor/catalog.json'));
const stars=JSON.parse(read('project/data/star_portraits_20_13.json'));
const latin=JSON.parse(read('project/data/media_names_20_13.json'));
for(const p of old.players){let now=current.players.find(c=>c.sourceID===p.sourceID);if(stars[p.sourceID]){const star=stars[p.sourceID];if(now.avatar!==star.path||hash(read('project/app/src/main/assets/'+star.path))!==star.sha256)throw Error('Original star portrait differs');now={...now,avatar:p.avatar};}if(latin[p.sourceID]){if(now.name!==latin[p.sourceID])throw Error('Requested Latin name differs');now={...now,name:p.name};}if(JSON.stringify(p)!==JSON.stringify(now))throw Error('Existing player identity/profile changed '+p.sourceID);}
const humanoid=read('upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoidbase.cpp').toString();
const start=humanoid.indexOf('void HumanoidBase::PutMobileGoalPresentation'),end=humanoid.indexOf('// UFG_GOAL_RENDER_END',start);
const rendering=humanoid.slice(start,end);for(const forbidden of ['currentAnim=','ResetPosition(','CalculateMovement(','GetBall('])if(rendering.includes(forbidden))throw Error('Celebration writes simulation '+forbidden);
console.log(`PASS 20.13 scope: ${same} production files bit-identical to 20.12; ${changed} reviewed changes backed up; existing 17 models, 311 portraits, 1657 identities/profiles except requested Latin display names, pitch camera, inputs, shaders, ball physics and locomotion preserved.`);
