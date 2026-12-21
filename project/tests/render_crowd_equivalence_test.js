// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-18.
// Local GLES shader/geometry fixture, not a captured phone frame or FPS result.
const fs=require('fs'),path=require('path'),{parse}=require('../tools/bake_stadium_ao'),{convert}=require('../tools/prepare_crowd_cards');
const root=path.resolve(__dirname,'../..'),assets='project/app/src/main/assets/',baseline='history/pre_camera_body_20_10/';
const read=n=>fs.readFileSync(path.join(root,n),'utf8');
const old=parse(read(assets+'media/objects/stadiums/test/mobile_stadium.ase'));
const chosen=old.filter(b=>b.material===30&&b.vertices[0][0]>64&&b.vertices[0][0]<69&&Math.abs(b.vertices[0][1])<17&&b.vertices[0][2]<2.5);
if(chosen.length<4)throw Error('End stand fixture missing');
function mesh(blocks){const streams=[[],[],[]];for(const b of blocks)for(let f=0;f<b.faces.length;f++)for(let k=0;k<3;k++){
 streams[0].push(...b.vertices[b.faces[f][k]]);
 streams[1].push(b.vertices[1][1]>b.vertices[0][1]?1:0,0,0);
 const uv=b.uv[b.tf[f][k]];streams[2].push(uv[0],1-uv[1],uv[2]);
}return streams.map(a=>Buffer.from(new Float32Array(a).buffer).toString('base64'));}
const meshes=[mesh(chosen),mesh(chosen)];
const shaders=[baseline,''].map(prefix=>Object.fromEntries(['simple.vert','mobile.frag'].map(n=>[n,read(prefix+assets+'media/shaders/'+n)])));
const atlas='data:image/png;base64,'+fs.readFileSync(path.join(root,assets+'media/textures/stadium/crowd01.png')).toString('base64');
const script=String.raw`
(async()=>{try{
 const canvas=document.createElement('canvas');canvas.width=1920;canvas.height=720;
 const gl=canvas.getContext('webgl2',{preserveDrawingBuffer:true,antialias:true});if(!gl)throw Error('WebGL2 missing');
 function shader(type,s){s=s.replace(/#version[^\n]*\n/,'');s='#version 300 es\nprecision highp float;precision highp int;\n#define texture2D texture\n#define UFG_LINEAR_OUTPUT\n'+s;let q=gl.createShader(type);gl.shaderSource(q,s);gl.compileShader(q);if(!gl.getShaderParameter(q,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(q));return q;}
 function program(s){let p=gl.createProgram();gl.attachShader(p,shader(gl.VERTEX_SHADER,s['simple.vert']));gl.attachShader(p,shader(gl.FRAGMENT_SHADER,s['mobile.frag']));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;}
 const tex=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,tex);let image=new Image();await new Promise((ok,no)=>{image.onload=ok;image.onerror=no;image.src=atlas;});gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,gl.RGBA,gl.UNSIGNED_BYTE,image);gl.generateMipmap(gl.TEXTURE_2D);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 const norm=a=>{let n=Math.hypot(...a);return a.map(v=>v/n);},cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),sub=(a,b)=>a.map((v,i)=>v-b[i]);
 function matrices(eye,target,near){let z=norm(sub(eye,target)),x=norm(cross([0,0,1],z)),y=cross(z,x),v=[x[0],y[0],z[0],0,x[1],y[1],z[1],0,x[2],y[2],z[2],0,-dot(x,eye),-dot(y,eye),-dot(z,eye),1],f=1/Math.tan(40*Math.PI/360),far=220;
 return [v,[f/(16/9),0,0,0,0,f,0,0,0,0,(far+near)/(near-far),-1,0,0,2*near*far/(near-far),0]];}
 const shots=[{eye:[46,-4,5],target:[66,0,2]},{eye:[58,-17,4],target:[66,0,2]},{eye:[60,0,3],target:[66,0,2]}];
 const identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1],counts=[],raster=[];
 gl.enable(gl.DEPTH_TEST);gl.enable(gl.CULL_FACE);gl.cullFace(gl.BACK);gl.enable(gl.SCISSOR_TEST);
 for(let version=0;version<2;version++){
  const p=program(shaders[version]);gl.useProgram(p);const data=meshes[version].map(s=>new Float32Array(Uint8Array.from(atob(s),c=>c.charCodeAt(0)).buffer));
  const vao=gl.createVertexArray();gl.bindVertexArray(vao);['position','normal','texcoord'].forEach((name,i)=>{let loc=gl.getAttribLocation(p,name);if(loc<0)return;let b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,data[i],gl.STATIC_DRAW);gl.vertexAttribPointer(loc,3,gl.FLOAT,false,0,0);gl.enableVertexAttribArray(loc);});
  gl.uniformMatrix4fv(gl.getUniformLocation(p,'modelMatrix'),false,identity);gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),1,2.4);gl.uniform1f(gl.getUniformLocation(p,'crowddetailcolumns'),0);gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);
  for(let j=0;j<3;j++){
   let x=j*640,y=0;gl.viewport(x,y,640,360);gl.scissor(x,y,640,360);gl.clearColor(.12,.15,.17,1);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
   const [v,pr]=matrices(shots[j].eye,shots[j].target,.5);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,v);gl.uniformMatrix4fv(gl.getUniformLocation(p,'projectionMatrix'),false,pr);gl.drawArrays(gl.TRIANGLES,0,data[0].length/3);
   let pixels=new Uint8Array(640*360*4);gl.readPixels(x,y,640,360,gl.RGBA,gl.UNSIGNED_BYTE,pixels);let count=0;for(let i=0;i<pixels.length;i+=4)if(Math.abs(pixels[i]-31)+Math.abs(pixels[i+1]-38)+Math.abs(pixels[i+2]-43)>30)count++;counts.push(count);raster.push(pixels);
  }
 }
 if(gl.getError()!==gl.NO_ERROR)throw Error('GL error');
 if(counts.slice(3).some(n=>n<1000))throw Error('New end stand missing: '+counts);
 let maximumDelta=0,differentAlpha=0;for(let j=0;j<3;j++){const a=raster[j],b=raster[j+3];for(let i=0;i<a.length;i++){maximumDelta=Math.max(maximumDelta,Math.abs(a[i]-b[i]));if(i%4===3&&a[i]!==b[i])differentAlpha++;}}if(maximumDelta>1||differentAlpha)throw Error('Hoisting changed same-viewport pixels '+maximumDelta+' alpha '+differentAlpha);
 const labelled=document.createElement('canvas');labelled.width=1920;labelled.height=720;let ctx=labelled.getContext('2d');ctx.drawImage(canvas,0,0);ctx.fillStyle='white';ctx.font='18px sans-serif';
 for(let k=0;k<6;k++)ctx.fillText((k<3?'20.9':'20.10 / same quality')+' / '+['front','oblique','close replay'][k%3],k%3*640+16,Math.floor(k/3)*360+26);
 document.getElementById('preview').src=labelled.toDataURL('image/png');document.getElementById('result').textContent='PASS actual crowd shader before/after per-person hoisting: three camera angles; max RGBA difference '+maximumDelta+' levels, identical alpha; visible counts '+counts.join(', ')+'. No texture or geometry reduction; not phone FPS.';
}catch(e){document.getElementById('result').textContent='FAIL '+e.stack;}})();`;
const out=path.join(root,'project/verification/crowd_equivalence');fs.mkdirSync(out,{recursive:true});fs.writeFileSync(path.join(out,'preview.html'),'<!doctype html><pre id="result">RUNNING</pre><img id="preview"><script>const '+Object.entries({meshes,shaders,atlas}).map(([k,v])=>k+'='+JSON.stringify(v)).join(',')+';'+script+'</script>');
console.log('Crowd fixture prepared: '+chosen.length+' end-stand panels.');
