// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Historical scope checks only. Verify the exact current V20.8 delta before
// returning its immutable V20.7 predecessor. Behavior tests use current files.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..'),manifest=JSON.parse(fs.readFileSync(path.join(__dirname,'reference_visual_room_20_8_changes.json')));
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
if(hash(fs.readFileSync(path.join(__dirname,'reference_visual_room_20_8_baseline.json')))!==manifest.baselineSha256)throw Error('V20.7 baseline replaced');
function relative(file){return typeof file==='string'?path.relative(root,path.resolve(file)).replaceAll('\\','/'):'_';}
function readFileSync(file,options){const name=relative(file),change=manifest.changes[name];let b=fs.readFileSync(file);if(change){if(hash(b)!==change.after)throw Error('Unreviewed V20.8 delta '+name);b=fs.readFileSync(path.join(root,'history/pre_visual_room_20_8',name));if(hash(b)!==change.before)throw Error('Historical V20.7 backup changed '+name);}return typeof options==='string'?b.toString(options):b;}
function readdirSync(dir,options){return fs.readdirSync(dir,options).filter(e=>!manifest.added[relative(path.join(dir,typeof e==='string'?e:e.name))]);}
module.exports={readFileSync,readdirSync};
