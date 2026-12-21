// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
'use strict';
// Executes the actual production vertex shaders, not a hand-written substitute.
const fs=require('fs'),path=require('path');
const {chromium}=require('playwright');
const project=path.resolve(__dirname,'..'),assets=path.join(project,'app/src/main/assets'),models=path.join(assets,'media/objects/players/donor');
const streams=[[],[],[],[]];let modelCount=0;
for(const file of fs.readdirSync(models).filter(f=>f.endsWith('.ufgp'))){
 const bytes=fs.readFileSync(path.join(models,file));let offset=8;
 const uint=()=>{const x=bytes.readUInt32LE(offset);offset+=4;return x;};
 const real=()=>{const x=bytes.readFloatLE(offset);offset+=4;return x;};
 const parts=uint(),count=uint(),weights=[];
 for(let i=0;i<count;i++){offset+=12;const packed=[real(),real(),real()];let total=0;const bones=[];
  for(const x of packed){const id=Math.floor(x*.1),weight=(x-id*10)/9;total+=weight;if(weight>.01)bones.push([id,weight]);}
  weights.push(bones.map(([id,w])=>[id,bones.length===1?1:w/total]));
 }
 let v=0;
 for(let p=0;p<parts;p++){
  const len=uint();offset+=len;uint();const nv=uint(),ni=uint();
  for(let i=0;i<nv;i++,v++){
   for(let k=0;k<3;k++)streams[0].push(real());for(let k=0;k<3;k++)streams[1].push(real());offset+=8;
   const bones=weights[v];for(let k=0;k<3;k++){streams[2].push(bones[k]?.[0]||0);streams[3].push(bones[k]?.[1]||0);}
  }offset+=ni*4;
 }modelCount++;
}
const encoded=streams.map(a=>Buffer.from(new Float32Array(a).buffer).toString('base64'));
const sources=Object.fromEntries(['simple.vert','zphase.vert'].map(n=>[n,fs.readFileSync(path.join(assets,'media/shaders',n),'utf8')]));
(async()=>{
 const browser=await chromium.launch({executablePath:'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',headless:true,args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
 try{
  const page=await browser.newPage();
  const result=await page.evaluate(({encoded,sources})=>{
   const arrays=encoded.map(s=>{const raw=atob(s),b=new Uint8Array(raw.length);for(let i=0;i<b.length;i++)b[i]=raw.charCodeAt(i);return new Float32Array(b.buffer);});
   const gl=document.createElement('canvas').getContext('webgl2');if(!gl)throw Error('No WebGL2');
   const compile=(type,code)=>{const s=gl.createShader(type);gl.shaderSource(s,code);gl.compileShader(s);if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));return s;};
   const palette=new Float32Array(156);for(let j=0;j<13;j++){
    const a=.13*j,c=Math.cos(a),s=Math.sin(a);palette.set([c,s,0,-s,c,0,0,0,1,-.02*j,.01*j,.12*j],j*12);
   }
   const count=arrays[0].length/3,identity=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);const results=[];
   for(const name of ['simple.vert','zphase.vert']){
    const shader='#version 300 es\nprecision highp float;precision highp int;\n'+sources[name].replace(/#version[^\n]*\n/,'');
    const program=gl.createProgram();gl.attachShader(program,compile(gl.VERTEX_SHADER,shader));gl.attachShader(program,compile(gl.FRAGMENT_SHADER,'#version 300 es\nprecision highp float;out vec4 color;void main(){color=vec4(1.0);}'));
    for(const [i,n]of ['position','normal','texcoord','tangent','bitangent'].entries())gl.bindAttribLocation(program,i,n);
    const capture=name==='simple.vert'?'frag_position':'gl_Position';gl.transformFeedbackVaryings(program,[capture],gl.INTERLEAVED_ATTRIBS);gl.linkProgram(program);if(!gl.getProgramParameter(program,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(program));gl.useProgram(program);
    const vao=gl.createVertexArray();gl.bindVertexArray(vao);
    for(const [i,stream]of [[0,0],[1,1],[3,2],[4,3]]){const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,arrays[stream],gl.STATIC_DRAW);gl.vertexAttribPointer(i,3,gl.FLOAT,false,0,0);gl.enableVertexAttribArray(i);}
    for(const n of ['modelMatrix','viewMatrix','projectionMatrix'])gl.uniformMatrix4fv(gl.getUniformLocation(program,n),false,identity);
    gl.uniform1f(gl.getUniformLocation(program,'playerskin'),1);gl.uniform3fv(gl.getUniformLocation(program,'skinColumns[0]'),palette);
    const feedback=gl.createTransformFeedback();gl.bindTransformFeedback(gl.TRANSFORM_FEEDBACK,feedback);const out=gl.createBuffer();gl.bindBuffer(gl.TRANSFORM_FEEDBACK_BUFFER,out);gl.bufferData(gl.TRANSFORM_FEEDBACK_BUFFER,count*16,gl.STREAM_READ);gl.bindBufferBase(gl.TRANSFORM_FEEDBACK_BUFFER,0,out);
    gl.enable(gl.RASTERIZER_DISCARD);gl.beginTransformFeedback(gl.POINTS);gl.drawArrays(gl.POINTS,0,count);gl.endTransformFeedback();gl.disable(gl.RASTERIZER_DISCARD);
    const values=new Float32Array(count*4);gl.getBufferSubData(gl.TRANSFORM_FEEDBACK_BUFFER,0,values);if(gl.getError()!==gl.NO_ERROR)throw Error('GPU transform-feedback error');
    let error=0;for(let v=0;v<count;v++)for(let row=0;row<3;row++){
     let expected=0;for(let b=0;b<3;b++){const j=arrays[2][v*3+b]*12,w=arrays[3][v*3+b];expected+=w*(palette[j+row]*arrays[0][v*3]+palette[j+3+row]*arrays[0][v*3+1]+palette[j+6+row]*arrays[0][v*3+2]+palette[j+9+row]);}
     if(!Number.isFinite(values[v*4+row]))throw Error('Nonfinite GPU vertex');error=Math.max(error,Math.abs(expected-values[v*4+row]));
    }
    if(error>1e-5)throw Error(name+' position mismatch '+error);results.push({shader:name,vertices:count,maxPositionError:error});
   }return results;
  },{encoded,sources});
  console.log('PASS production GPU skinning, '+modelCount+' complete models: '+JSON.stringify(result));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
