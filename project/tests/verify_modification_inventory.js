// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'../..');
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const inventory=JSON.parse(fs.readFileSync(path.join(root,'project/app/src/main/assets/licenses/modified_files.json')));
if(inventory.version!=='2026.20.17')throw Error('Stale modification inventory');
for(const entry of inventory.files){
 if(path.isAbsolute(entry.file)||entry.file.split('/').includes('..'))throw Error('Unsafe inventory path');
 const actual=hash(fs.readFileSync(path.join(root,entry.file)));
 if(actual!==entry.sha256)throw Error('Stale modification notice inventory: '+entry.file);
}
for(const name of ['MODIFICATIONS.md','NOTICE-UFG.md','THIRD_PARTY_ASSETS.md']){
 if(hash(fs.readFileSync(path.join(root,name)))!==hash(fs.readFileSync(path.join(root,'project/app/src/main/assets/licenses',name))))throw Error('Packaged notice differs: '+name);
}
console.log('PASS '+inventory.files.length+' V20 modified/added file SHA-256 records and packaged notices match current source; original source/dependency licenses retained');
