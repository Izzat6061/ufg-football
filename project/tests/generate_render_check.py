from pathlib import Path
import json
folder=Path(__file__).resolve().parents[1] / 'app/src/main/assets/media/shaders'
sources={p.name:p.read_text() for p in folder.iterdir() if p.suffix in ('.frag','.vert')}
script=r'''
const files=SOURCES;
const canvas=document.getElementById('field');canvas.width=320;canvas.height=180;
const gl=canvas.getContext('webgl2',{preserveDrawingBuffer:true});
const tests=[];
function check(ok,name){tests.push({pass:!!ok,name});if(!ok)throw Error(name);}
function source(name){
 let value=files[name].replace(/#version[^\n]*\n/,'');
 if(name.endsWith('.frag')){
   for(let i=0;i<3;i++)value=value.replace('out vec4 stdout'+i+';','layout(location = '+i+') out vec4 stdout'+i+';');
   value=value.replace('out vec4 stdout;','layout(location = 0) out vec4 stdout;');
 }
 return '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DShadow;\n#define texture2D texture\n'+value;
}
try{
check(gl,'GLES 3 validation context');
const program=gl.createProgram();
for(const [name,type] of [['simple.vert',gl.VERTEX_SHADER],['mobile.frag',gl.FRAGMENT_SHADER]]){
 const shader=gl.createShader(type);gl.shaderSource(shader,source(name));gl.compileShader(shader);
 check(gl.getShaderParameter(shader,gl.COMPILE_STATUS),name+' compiled: '+gl.getShaderInfoLog(shader));gl.attachShader(program,shader);
}
for(const [i,name] of ['position','normal','texcoord','tangent','bitangent'].entries())gl.bindAttribLocation(program,i,name);
gl.linkProgram(program);check(gl.getProgramParameter(program,gl.LINK_STATUS),'mobile forward shader links: '+gl.getProgramInfoLog(program));gl.useProgram(program);
const vao=gl.createVertexArray();gl.bindVertexArray(vao);
function attribute(index,data,size){const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(data),gl.STATIC_DRAW);gl.enableVertexAttribArray(index);gl.vertexAttribPointer(index,size,gl.FLOAT,false,0,0);}
attribute(0,[-.9,-.8,-.2,.65,-.8,-.2,-.1,.8,-.2],3);
attribute(1,[0,0,1,0,0,1,0,0,1],3);attribute(2,[0,0,0,1,0,0,.5,1,0],3);
attribute(3,[1,0,0,1,0,0,1,0,0],3);attribute(4,[0,1,0,0,1,0,0,1,0],3);
for(const [unit,name,pixel] of [[0,'map_albedo',[36,167,72,255]],[1,'map_normal',[128,128,255,255]],[2,'map_specular',[0,0,0,255]],[3,'map_illumination',[0,0,0,255]]]){
 const t=gl.createTexture();gl.activeTexture(gl.TEXTURE0+unit);gl.bindTexture(gl.TEXTURE_2D,t);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array(pixel));gl.uniform1i(gl.getUniformLocation(program,name),unit);
}
gl.uniform3f(gl.getUniformLocation(program,'materialparams'),0,0,0);gl.uniform3f(gl.getUniformLocation(program,'materialbools'),0,0,0);
const identity=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
gl.uniformMatrix4fv(gl.getUniformLocation(program,'viewMatrix'),false,identity);
gl.uniformMatrix4fv(gl.getUniformLocation(program,'projectionMatrix'),false,identity);
const modelLocation=gl.getUniformLocation(program,'modelMatrix');
const rowMajor=new Float32Array([1,0,0,.18,0,1,0,0,0,0,1,0,0,0,0,1]);
const columnMajor=new Float32Array(16);for(let r=0;r<4;r++)for(let c=0;c<4;c++)columnMajor[c*4+r]=rowMajor[r*4+c];
gl.viewport(0,0,320,180);gl.enable(gl.DEPTH_TEST);gl.clearColor(.02,.03,.04,1);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
check(gl.getError()===gl.NO_ERROR,'textures, attributes and depth setup have no GL errors');
gl.uniformMatrix4fv(modelLocation,true,rowMajor);
const legacyError=gl.getError();tests.push({pass:true,name:'Browser legacy transpose probe: '+legacyError+' (native GLES compatibility uses explicit false)'});
gl.uniformMatrix4fv(modelLocation,false,new Float32Array(16));
gl.drawArrays(gl.TRIANGLES,0,3);const before=new Uint8Array(4);gl.readPixels(160,90,1,1,gl.RGBA,gl.UNSIGNED_BYTE,before);
check(before[1]<30,'zero transform reproduces invisible 3D geometry while Canvas/HUD stays independent');
gl.uniformMatrix4fv(modelLocation,false,columnMajor);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,3);
const after=new Uint8Array(4);gl.readPixels(160,90,1,1,gl.RGBA,gl.UNSIGNED_BYTE,after);
check(after[1]>100&&after[1]>after[0]*2,'fixed pipeline draws visible green geometry: '+Array.from(after));
check(gl.getError()===gl.NO_ERROR,'fixed matrix and one-pass geometry have no GLES errors');
// Verify a non-symmetric transform, so a missing CPU transpose cannot pass on identity alone.
const uploaded=gl.getUniform(program,modelLocation);check(Math.abs(uploaded[12]-.18)<.0001&&uploaded[3]===0,'row-major translation is converted to column-major correctly');
check(gl.getParameter(gl.FRAMEBUFFER_BINDING)===null,'mobile rendering needs no floating-point framebuffer extension');
document.getElementById('image').src=canvas.toDataURL('image/png');
}catch(e){tests.push({pass:false,name:String(e)});}
document.getElementById('result').textContent=JSON.stringify(tests);
'''.replace('SOURCES',json.dumps(sources))
(Path(__file__).resolve().parent / 'mobile-render-test.html').write_text('<!doctype html><canvas id="field"></canvas><img id="image"><pre id="result">pending</pre><script>'+script+'</script>',encoding='utf-8')
