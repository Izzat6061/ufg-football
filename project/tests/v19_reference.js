// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path'),zlib=require('zlib');
const root=path.resolve(__dirname,'../..'),archive=fs.readFileSync(path.resolve(root,'../../outputs/UFG_Fotball_2026_v18_Dynamic_Wide_Source.zip')),prefix='UFG_Fotball_2026_v18_Dynamic_Wide/',entries=new Map();let end=archive.length-22;while(archive.readUInt32LE(end)!==0x06054b50)end--;let p=archive.readUInt32LE(end+16);
for(let i=0;i<archive.readUInt16LE(end+10);i++){
 const n=archive.toString('utf8',p+46,p+46+archive.readUInt16LE(p+28));if(n.startsWith(prefix)&&!n.endsWith('/'))entries.set(n.slice(prefix.length),{offset:archive.readUInt32LE(p+42),size:archive.readUInt32LE(p+20),method:archive.readUInt16LE(p+10)});p+=46+archive.readUInt16LE(p+28)+archive.readUInt16LE(p+30)+archive.readUInt16LE(p+32);
}
function before(n){const r=entries.get(n);if(!r)throw Error('Missing frozen V18 entry '+n);const a=r.offset+30+archive.readUInt16LE(r.offset+26)+archive.readUInt16LE(r.offset+28),b=archive.subarray(a,a+r.size);return r.method===8?zlib.inflateRawSync(b):b;}
module.exports={root,before,entries};
