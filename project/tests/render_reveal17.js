// UFG_MODIFIED_NOTICE: Actual production sampler policy and close eye regression, 2026-11-17.
const fs=require('fs'),p=require('path'),vm=require('vm');let source=fs.readFileSync(p.join(__dirname,'render_reveal.js'),'utf8');
const eyes=process.argv.includes('--eyes');
source=source.replace("'project/verification/reveal/gpu'",eyes?"'project/verification/reveal17/eyes'":"'project/verification/reveal17/gpu'");
source=source.replace('const model=process.argv[2]',"const wrapping=JSON.parse(fs.readFileSync(path.join(root,'project/verification/presentation17/wrapping.json')));\nconst model=process.argv[2]");
source=source.replace('let kit=uint(),nv=uint()', 'let authored=texture;let kit=uint(),nv=uint()');
source=source.replace('parts.push({stride:', 'parts.push({wrap:wrapping[model][authored],authored,stride:');
source=source.replace('gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE','gl.TEXTURE_WRAP_S,part.wrap[0]?gl.REPEAT:gl.CLAMP_TO_EDGE').replace('gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE','gl.TEXTURE_WRAP_T,part.wrap[1]?gl.REPEAT:gl.CLAMP_TO_EDGE');
if(eyes){
 source=source.replace('.filter(f=>f.model===model)', '.filter(f=>f.model===model&&f.time===7000).flatMap(f=>[{...f,broken:true},{...f,broken:false}])');
 source=source.replace('const t=frame.time,eye=',`const eyePart=parts.find(p=>p.authored.endsWith('skin_2.png'));let center=[0,0,0],points=eyePart.cpu.length/eyePart.stride;
 for(let v=0;v<points;v++){let o=v*eyePart.stride;for(let j=0;j<eyePart.influences;j++){let b=eyePart.cpu[o+8+j]*12,w=eyePart.cpu[o+8+eyePart.influences+j];for(let r=0;r<3;r++)center[r]+=w*(frame.palette[b+r]*eyePart.cpu[o]+frame.palette[b+3+r]*eyePart.cpu[o+1]+frame.palette[b+6+r]*eyePart.cpu[o+2]+frame.palette[b+9+r])/points;}}
 const focus=[center[0],center[2],-center[1]+frame.distance],t=frame.time,eye=`);
 source=source.replace("matrix=matrices(eye,training?[frame.camera[0],1,frame.camera[1]+2]:null)","matrix=matrices([focus[0],focus[1],focus[2]+.62],focus)");
 source=source.replace('gl.bindTexture(gl.TEXTURE_2D,part.tex);gl.drawElements',`gl.bindTexture(gl.TEXTURE_2D,part.tex);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,frame.broken?gl.CLAMP_TO_EDGE:(part.wrap[0]?gl.REPEAT:gl.CLAMP_TO_EDGE));gl.drawElements`);
 source=source.replace("img.id='frame_'+t;","img.id='frame_'+(frame.broken?0:1);");
}
vm.runInNewContext(source,{require,process,__dirname,console,Buffer},{filename:__filename});
