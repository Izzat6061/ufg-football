// Actual production shaders, with geometry, HDR/SSAO, directional lighting and postprocess.
// readPixels is for verification only and is never used during normal gameplay.
const W=64,H=64,ident=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
gl.canvas.width=W;gl.canvas.height=H;gl.viewport(0,0,W,H);
function program(name){
 const p=gl.createProgram();
 for(const [ext,type] of [['.vert',gl.VERTEX_SHADER],['.frag',gl.FRAGMENT_SHADER]]){
  const s=gl.createShader(type);gl.shaderSource(s,source(name+ext,false));gl.compileShader(s);gl.attachShader(p,s);
 }
 gl.bindAttribLocation(p,0,'position');gl.bindAttribLocation(p,1,'normal');gl.bindAttribLocation(p,2,'texcoord');
 gl.bindAttribLocation(p,3,'tangent');gl.bindAttribLocation(p,4,'bitangent');gl.linkProgram(p);
 require(gl.getProgramParameter(p,gl.LINK_STATUS),name+' quality draw program linked');return p;
}
function texture(format=gl.RGBA16F,pixel=null){
 const t=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,t);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
 gl.texImage2D(gl.TEXTURE_2D,0,format,pixel?1:W,pixel?1:H,0,format===gl.DEPTH_COMPONENT24?gl.DEPTH_COMPONENT:gl.RGBA,
  format===gl.RGBA8?gl.UNSIGNED_BYTE:(format===gl.DEPTH_COMPONENT24?gl.UNSIGNED_INT:gl.HALF_FLOAT),pixel);return t;
}
function target(count,depth){
 const f=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,f);const ts=[];
 for(let i=0;i<count;i++){ts.push(texture());gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0+i,gl.TEXTURE_2D,ts[i],0);}
 let d=null;if(depth){d=texture(gl.DEPTH_COMPONENT24);gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,d,0);}
 gl.drawBuffers(ts.map((_,i)=>gl.COLOR_ATTACHMENT0+i));require(gl.checkFramebufferStatus(gl.FRAMEBUFFER)===gl.FRAMEBUFFER_COMPLETE,'quality pass framebuffer complete');
 return {f,ts,d};
}
function mat(p,n,value=ident){gl.uniformMatrix4fv(gl.getUniformLocation(p,n),false,value);}
function tex(p,n,unit,t){gl.activeTexture(gl.TEXTURE0+unit);gl.bindTexture(gl.TEXTURE_2D,t);gl.uniform1i(gl.getUniformLocation(p,n),unit);}
function attr(i,data){const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(data),gl.STATIC_DRAW);gl.vertexAttribPointer(i,3,gl.FLOAT,false,0,0);gl.enableVertexAttribArray(i);}
function frame(p){
 gl.useProgram(p);gl.uniform1f(gl.getUniformLocation(p,'contextWidth'),W);gl.uniform1f(gl.getUniformLocation(p,'contextHeight'),H);
 gl.uniform1f(gl.getUniformLocation(p,'contextX'),0);gl.uniform1f(gl.getUniformLocation(p,'contextY'),0);
 mat(p,'orthoProjectionMatrix');mat(p,'orthoViewMatrix');mat(p,'viewMatrix');mat(p,'projectionMatrix');mat(p,'modelMatrix');mat(p,'inverseProjectionViewMatrix');
 gl.uniform2f(gl.getUniformLocation(p,'cameraClip'),1,-.2);
}
const geometry=program('simple'),ambient=program('ambient'),lighting=program('lighting'),post=program('postprocess');
const mesh=gl.createVertexArray();gl.bindVertexArray(mesh);
attr(0,[-1,-1,-.2,1,-1,-.2,1,1,-.2,-1,-1,-.2,1,1,-.2,-1,1,-.2]);
attr(1,Array(6).fill([0,0,1]).flat());attr(2,Array(6).fill([.5,.5,0]).flat());
attr(3,Array(6).fill([1,0,0]).flat());attr(4,Array(6).fill([0,1,0]).flat());
const green=texture(gl.RGBA8,new Uint8Array([40,170,70,255])),noise=texture(gl.RGBA8,new Uint8Array([128,64,192,255]));
const shadow=texture(gl.DEPTH_COMPONENT24);
gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);
const g=target(3,true),accum=target(2,false);
gl.bindFramebuffer(gl.FRAMEBUFFER,g.f);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
gl.enable(gl.DEPTH_TEST);gl.depthMask(true);frame(geometry);tex(geometry,'map_albedo',0,green);
tex(geometry,'map_normal',1,noise);tex(geometry,'map_specular',2,noise);tex(geometry,'map_illumination',3,noise);
gl.uniform3f(gl.getUniformLocation(geometry,'materialparams'),.3,0,0);gl.uniform3f(gl.getUniformLocation(geometry,'materialbools'),0,0,0);
gl.drawArrays(gl.TRIANGLES,0,6);require(gl.getError()===gl.NO_ERROR,'full quality geometry writes MRT and depth');
gl.disable(gl.DEPTH_TEST);gl.depthMask(false);gl.bindFramebuffer(gl.FRAMEBUFFER,accum.f);
frame(ambient);tex(ambient,'map_albedo',0,g.ts[0]);tex(ambient,'map_normal',1,g.ts[1]);
tex(ambient,'map_depth',2,g.d);tex(ambient,'map_aux',3,g.ts[2]);tex(ambient,'map_noise',4,noise);
gl.uniform1f(gl.getUniformLocation(ambient,'ssaoStrength'),1);gl.uniform1f(gl.getUniformLocation(ambient,'ssaoRadius'),.18);
gl.uniform3fv(gl.getUniformLocation(ambient,'SSAO_kernel[0]'),new Float32Array(96).fill(.05));
gl.drawArrays(gl.TRIANGLES,0,6);require(gl.getError()===gl.NO_ERROR,'production SSAO/ambient pass draws');
frame(lighting);tex(lighting,'map_albedo',0,g.ts[0]);tex(lighting,'map_normal',1,g.ts[1]);tex(lighting,'map_depth',2,g.d);tex(lighting,'map_shadow',7,shadow);
gl.uniform1i(gl.getUniformLocation(lighting,'has_shadow'),0);gl.uniform3f(gl.getUniformLocation(lighting,'lightPosition'),0,0,8);
gl.uniform3f(gl.getUniformLocation(lighting,'cameraPosition'),0,0,2);gl.uniform3f(gl.getUniformLocation(lighting,'lightColor'),1,1,1);
gl.uniform1f(gl.getUniformLocation(lighting,'lightRadius'),100);gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE);gl.drawArrays(gl.TRIANGLES,0,6);gl.disable(gl.BLEND);
require(gl.getError()===gl.NO_ERROR,'production lighting blends into HDR target');
gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.drawBuffers([gl.BACK]);frame(post);
tex(post,'map_accumulation',0,accum.ts[0]);tex(post,'map_modifier',1,accum.ts[1]);tex(post,'map_depth',2,g.d);
gl.uniform1f(gl.getUniformLocation(post,'fogScale'),.5);gl.drawArrays(gl.TRIANGLES,0,6);
const pixel=new Uint8Array(4);gl.readPixels(W/2,H/2,1,1,gl.RGBA,gl.UNSIGNED_BYTE,pixel);
require(gl.getError()===gl.NO_ERROR,'production postprocess draws without GL errors');
require(pixel[1]>35&&pixel[1]>pixel[0]*1.4,'full quality pipeline returns visible green geometry: '+Array.from(pixel));
