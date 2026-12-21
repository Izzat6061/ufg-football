// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compatibility for historical scope tests only. Real behavior tests read the
// current production files. Exact V20.7 hashes are checked BEFORE returning a
// verified V20.6 view, so the old immutable baselines need not be recaptured.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const visualScope=require('./visual_room_scope_view');
const root=path.resolve(__dirname,'../..'),manifest=JSON.parse(fs.readFileSync(path.join(__dirname,'reference_room_changes.json')));
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
function relative(file){return typeof file==='string'?path.relative(root,path.resolve(file)).replaceAll('\\','/'):'_';}
function readFileSync(file,options){const name=relative(file),change=manifest.changes[name];let b=visualScope.readFileSync(file);if(change){if(hash(b)!==change.after)throw Error('Unreviewed current room delta '+name);b=fs.readFileSync(path.join(root,'history/pre_room_20_7',name));if(hash(b)!==change.before)throw Error('Changed historical room baseline '+name);}return typeof options==='string'?b.toString(options):b;}
function readdirSync(dir,options){return visualScope.readdirSync(dir,options).filter(e=>!manifest.added[relative(path.join(dir,typeof e==='string'?e:e.name))]);}
module.exports={readFileSync,readdirSync};
