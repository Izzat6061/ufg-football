// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
const fs=require('fs'),path=require('path');
const file=path.resolve(__dirname,'../app/src/main/assets/media/fonts/ubuntu/Ubuntu-B.ttf');
const b=fs.readFileSync(file),tables={};
for(let i=0;i<b.readUInt16BE(4);i++){let at=12+i*16;tables[b.toString('ascii',at,at+4)]=b.readUInt32BE(at+8);}
const cmap=tables.cmap;let sub=0;
for(let i=0;i<b.readUInt16BE(cmap+2);i++){let at=cmap+4+i*8,pos=cmap+b.readUInt32BE(at+4);if(b.readUInt16BE(pos)===4)sub=pos;}
if(!sub)throw Error('Expected Unicode BMP character map');
function glyph(cp){
  const n=b.readUInt16BE(sub+6)/2,ends=sub+14,starts=ends+n*2+2,deltas=starts+n*2,ranges=deltas+n*2;
  for(let i=0;i<n;i++)if(cp<=b.readUInt16BE(ends+i*2)){
    const start=b.readUInt16BE(starts+i*2);if(cp<start)return 0;
    const delta=b.readInt16BE(deltas+i*2),range=b.readUInt16BE(ranges+i*2);
    if(!range)return (cp+delta)&65535;
    const value=b.readUInt16BE(ranges+i*2+range+(cp-start)*2);return value?(value+delta)&65535:0;
  }return 0;
}
for(const cp of [...Array.from({length:64},(_,i)=>0x410+i),0x401,0x451])if(!glyph(cp))throw Error('Missing Cyrillic glyph U+'+cp.toString(16));
let copyright='';const names=tables.name;
for(let i=0;i<b.readUInt16BE(names+2);i++){let at=names+6+i*12;if(b.readUInt16BE(at+6)!==0)continue;
  let value=b.subarray(names+b.readUInt16BE(names+4)+b.readUInt16BE(at+10),names+b.readUInt16BE(names+4)+b.readUInt16BE(at+10)+b.readUInt16BE(at+8));
  copyright=b.readUInt16BE(at)===3?Buffer.from(value).swap16().toString('utf16le'):value.toString('ascii');break;
}
console.log('PASS actual bundled control/HUD font: all 66 Russian glyphs present. '+copyright);
