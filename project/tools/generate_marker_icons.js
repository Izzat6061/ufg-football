// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Code-native geometric UI icons; no font glyph or third-party art dependency.
const fs=require('fs'),path=require('path'),zlib=require('zlib');
const dir=path.resolve(__dirname,'../app/src/main/assets/media/menu');
function crc(b){let v=0xffffffff;for(const c of b){v^=c;for(let i=0;i<8;i++)v=(v>>>1)^((v&1)?0xedb88320:0);}return (v^0xffffffff)>>>0;}
function chunk(tag,data){const t=Buffer.from(tag),size=Buffer.alloc(4),sum=Buffer.alloc(4);size.writeUInt32BE(data.length);sum.writeUInt32BE(crc(Buffer.concat([t,data])));return Buffer.concat([size,t,data,sum]);}
for(const shape of ['selection_dot','press_helper']){
 const size=48,data=Buffer.alloc(size*(1+size*4));
 for(let y=0;y<size;y++)for(let x=0;x<size;x++){
  let alpha=0;for(let sy=0;sy<4;sy++)for(let sx=0;sx<4;sx++){
   const px=(x+(sx+.5)/4)/size,py=(y+(sy+.5)/4)/size;
   const inside=shape==='selection_dot'?Math.hypot(px-.5,py-.5)<.37:py>.18&&py<.86&&Math.abs(px-.5)<(.86-py)*.57;
   if(inside)alpha+=255/16;
  }
  const at=y*(1+size*4)+1+x*4;data[at]=45;data[at+1]=225;data[at+2]=166;data[at+3]=Math.round(alpha);
 }
 const h=Buffer.alloc(13);h.writeUInt32BE(size);h.writeUInt32BE(size,4);h[8]=8;h[9]=6;
 fs.writeFileSync(path.join(dir,shape+'.png'),Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',h),chunk('IDAT',zlib.deflateSync(data)),chunk('IEND',Buffer.alloc(0))]));
}
console.log('Generated two antialiased transparent geometry icons, independent of missing Unicode glyphs.');
