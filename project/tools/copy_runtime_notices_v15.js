// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Copy existing notices verbatim; no source/dependency license is replaced.
const fs=require('fs'),path=require('path');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/app/src/main/assets/licenses');
const copy=(src,name)=>fs.copyFileSync(path.join(root,src),path.join(out,name));
for(const name of ['MODIFICATIONS.md','NOTICE-UFG.md','THIRD_PARTY_ASSETS.md'])copy(name,name);
copy('project/app/src/main/assets/media/fonts/ubuntu/LICENCE.txt','Ubuntu-font.txt');
const gfx=fs.readFileSync(path.join(root,'deps/SDL2_gfx/SDL2_framerate.c'),'utf8');
fs.writeFileSync(path.join(out,'SDL2_gfx.txt'),gfx.slice(0,gfx.indexOf('*/')+2));
for(const file of ['stb_image.h']){
 const source=fs.readFileSync(path.join(root,'deps/SDL2_image/src',file),'utf8');
 const start=source.lastIndexOf('This software is available under 2 licenses');
 if(start<0)throw Error('Embedded stb license not found '+file);
 fs.writeFileSync(path.join(out,file+'.LICENSE.txt'),source.slice(start));
}
const sqlite=fs.readFileSync(path.join(root,'deps/sqlite3/sqlite3.c'),'utf8');
const dedication=sqlite.match(/\/\*\r?\n\*\* 2001 September 15[\s\S]*?\*\//);
if(!dedication)throw Error('SQLite original dedication not found');
fs.writeFileSync(path.join(out,'SQLite-core.txt'),dedication[0]);
console.log('Copied original runtime and font notices; existing engine/dependency licenses untouched.');
