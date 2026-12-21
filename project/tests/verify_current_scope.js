if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.17')){require('./verify_presentation17_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.16')){require('./verify_efcamera_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.15')){require('./verify_pressshot_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
if(require('fs').readFileSync(require('path').join(__dirname,'../app/build.gradle'),'utf8').includes('2026.20.14')){require('./verify_reveal_scope.js');process.exit(0);}
// UFG_MODIFIED_NOTICE: Dispatch current scope without weakening historical baselines, 2026-10-18.
const fs=require('fs'),path=require('path');
const gradle=fs.readFileSync(path.join(__dirname,'../app/build.gradle'),'utf8');
if(gradle.includes('2026.20.13'))require('./verify_media_scope.js');
else if(gradle.includes('2026.20.12'))require('./verify_rig_scope.js');
else if(gradle.includes('2026.20.11'))require('./verify_market_scope.js');
else require('./verify_20_10_scope_historical.js');
