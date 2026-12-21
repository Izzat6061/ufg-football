// Controlled rendering with actual production shaders. This is not a phone/stadium screenshot.
const TW=96,TH=64,I=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
function testProgram(name,archive){
 const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,source(archive[name+'.vert'],false)));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(archive[name+'.frag'],false)));
 for(const [index,key] of ['position','normal','texcoord','tangent','bitangent'].entries())gl.bindAttribLocation(p,index,key);
 gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;
}
const oldPrograms={},newPrograms={};for(const name of ['simple','ambient','lighting','postprocess']){oldPrograms[name]=testProgram(name,REFERENCE);newPrograms[name]=testProgram(name,SOURCES);}
function attr(index,data){const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(data),gl.STATIC_DRAW);gl.vertexAttribPointer(index,3,gl.FLOAT,false,0,0);gl.enableVertexAttribArray(index);}
const plane=gl.createVertexArray();gl.bindVertexArray(plane);
attr(0,[-1,-1,-.2,1,-1,-.2,1,1,-.2,-1,-1,-.2,1,1,-.2,-1,1,-.2]);
attr(1,Array(6).fill([0,0,1]).flat());attr(2,Array(6).fill([.5,.5,0]).flat());attr(3,Array(6).fill([1,0,0]).flat());attr(4,Array(6).fill([0,1,0]).flat());
function frame(p,width,height){gl.useProgram(p);for(const key of ['orthoProjectionMatrix','orthoViewMatrix','viewMatrix','projectionMatrix','modelMatrix','inverseProjectionMatrix','inverseProjectionViewMatrix'])gl.uniformMatrix4fv(gl.getUniformLocation(p,key),false,I);gl.uniform1f(gl.getUniformLocation(p,'contextWidth'),width);gl.uniform1f(gl.getUniformLocation(p,'contextHeight'),height);gl.uniform1f(gl.getUniformLocation(p,'contextX'),0);gl.uniform1f(gl.getUniformLocation(p,'contextY'),0);gl.uniform2f(gl.getUniformLocation(p,'cameraClip'),1,-.2);}
function bind(p,key,unit,texture){gl.activeTexture(gl.TEXTURE0+unit);gl.bindTexture(gl.TEXTURE_2D,texture);gl.uniform1i(gl.getUniformLocation(p,key),unit);}
function imageTarget(internal,format,width,height,linear=false,pixel=null){
 const t=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,t);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,linear?gl.LINEAR:gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,linear?gl.LINEAR:gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
 const type=internal===gl.DEPTH_COMPONENT24?gl.UNSIGNED_INT:pixel?gl.UNSIGNED_BYTE:gl.HALF_FLOAT;
 gl.texImage2D(gl.TEXTURE_2D,0,internal,width,height,0,format,type,pixel);return t;
}
function mrt(formats,width,height,depth,linear){
 const f=gl.createFramebuffer();gl.bindFramebuffer(gl.FRAMEBUFFER,f);const textures=formats.map((fmt,i)=>{const t=imageTarget(fmt[0],fmt[1],width,height,linear);gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0+i,gl.TEXTURE_2D,t,0);return t;});
 const d=depth?imageTarget(gl.DEPTH_COMPONENT24,gl.DEPTH_COMPONENT,width,height):null;if(d)gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,d,0);gl.drawBuffers(textures.map((t,i)=>gl.COLOR_ATTACHMENT0+i));
 if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Pipeline framebuffer incomplete');return {f,textures,d};
}
function render(progs,compact,color,light,scale=1,modern=true){
 gl.canvas.width=TW;gl.canvas.height=TH;const rw=Math.round(TW*scale),rh=Math.round(TH*scale);
 gl.bindVertexArray(plane);gl.activeTexture(gl.TEXTURE0);
 const material=imageTarget(gl.SRGB8_ALPHA8,gl.RGBA,1,1,false,new Uint8Array([...color,255]));const noise=imageTarget(gl.RGBA8,gl.RGBA,1,1,false,new Uint8Array([128,64,192,255]));
 const shadow=imageTarget(gl.DEPTH_COMPONENT24,gl.DEPTH_COMPONENT,rw,rh);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);
 const rgba=[gl.RGBA16F,gl.RGBA],g=mrt([rgba,rgba,compact?[gl.R16F,gl.RED]:rgba],rw,rh,true,false),a=mrt([rgba,compact?[gl.RG16F,gl.RG]:rgba],rw,rh,false,modern);
 gl.bindFramebuffer(gl.FRAMEBUFFER,g.f);gl.drawBuffers([gl.COLOR_ATTACHMENT0,gl.COLOR_ATTACHMENT1,gl.COLOR_ATTACHMENT2]);gl.viewport(0,0,rw,rh);gl.enable(gl.DEPTH_TEST);gl.depthMask(true);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
 frame(progs.simple,rw,rh);bind(progs.simple,'map_albedo',0,material);bind(progs.simple,'map_normal',1,noise);bind(progs.simple,'map_specular',2,noise);bind(progs.simple,'map_illumination',3,noise);gl.uniform3f(gl.getUniformLocation(progs.simple,'materialparams'),.3,0,.1);gl.uniform3f(gl.getUniformLocation(progs.simple,'materialbools'),0,0,0);gl.drawArrays(gl.TRIANGLES,0,6);
 gl.bindFramebuffer(gl.FRAMEBUFFER,a.f);gl.disable(gl.DEPTH_TEST);gl.depthMask(false);gl.drawBuffers([gl.COLOR_ATTACHMENT0,gl.COLOR_ATTACHMENT1]);
 frame(progs.ambient,rw,rh);bind(progs.ambient,'map_albedo',0,g.textures[0]);bind(progs.ambient,'map_normal',1,g.textures[1]);bind(progs.ambient,'map_depth',2,g.d);bind(progs.ambient,'map_aux',3,g.textures[2]);bind(progs.ambient,'map_noise',4,noise);gl.uniform1f(gl.getUniformLocation(progs.ambient,'ssaoStrength'),1);gl.uniform1f(gl.getUniformLocation(progs.ambient,'ssaoRadius'),.18);gl.uniform3fv(gl.getUniformLocation(progs.ambient,'SSAO_kernel[0]'),new Float32Array(96).fill(.05));gl.drawArrays(gl.TRIANGLES,0,6);
 frame(progs.lighting,rw,rh);bind(progs.lighting,'map_albedo',0,g.textures[0]);bind(progs.lighting,'map_normal',1,g.textures[1]);bind(progs.lighting,'map_depth',2,g.d);bind(progs.lighting,'map_shadow',7,shadow);gl.uniform1i(gl.getUniformLocation(progs.lighting,'has_shadow'),0);gl.uniform3f(gl.getUniformLocation(progs.lighting,'lightPosition'),0,6,6);gl.uniform3f(gl.getUniformLocation(progs.lighting,'cameraPosition'),0,0,2);gl.uniform3f(gl.getUniformLocation(progs.lighting,'lightColor'),light,light,light);gl.uniform1f(gl.getUniformLocation(progs.lighting,'lightRadius'),100);gl.drawBuffers(modern?[gl.COLOR_ATTACHMENT0]:[gl.COLOR_ATTACHMENT0,gl.COLOR_ATTACHMENT1]);gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE);gl.drawArrays(gl.TRIANGLES,0,6);gl.disable(gl.BLEND);
 gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.drawBuffers([gl.BACK]);gl.viewport(0,0,TW,TH);frame(progs.postprocess,TW,TH);bind(progs.postprocess,'map_accumulation',0,a.textures[0]);bind(progs.postprocess,'map_modifier',1,a.textures[1]);bind(progs.postprocess,'map_depth',2,g.d);gl.uniform1f(gl.getUniformLocation(progs.postprocess,'fogScale'),.5);gl.drawArrays(gl.TRIANGLES,0,6);
 const pixels=new Uint8Array(TW*TH*4);gl.readPixels(0,0,TW,TH,gl.RGBA,gl.UNSIGNED_BYTE,pixels);if(gl.getError()!==gl.NO_ERROR)throw Error('GL error in production shader pipeline');
 for(const t of [...g.textures,...a.textures,g.d,material,noise,shadow])gl.deleteTexture(t);gl.deleteFramebuffer(g.f);gl.deleteFramebuffer(a.f);return pixels;
}
const cases=[['Gazon',[40,110,45],.75],['Tribuna',[64,70,84],0],['Oq libos',[210,210,210],.75],['Terisi',[160,120,90],.75]];
const before=document.createElement('canvas'),after=document.createElement('canvas');for(const c of [before,after]){c.width=TW*2;c.height=(TH+25)*2;}
function tile(canvas,pixels,index,label){const g=canvas.getContext('2d'),x=(index%2)*TW,y=Math.floor(index/2)*(TH+25);const data=new ImageData(new Uint8ClampedArray(pixels),TW,TH);g.putImageData(data,x,y+25);g.fillStyle='#091426';g.fillRect(x,y,TW,25);g.fillStyle='#ffffff';g.font='12px sans-serif';g.fillText(label,x+5,y+17);}
function luminance(p){return .2126*p[0]+.7152*p[1]+.0722*p[2];}
for(let i=0;i<cases.length;i++){
 const [name,color,light]=cases[i],previous=render(oldPrograms,false,color,light,1,false),current=render(newPrograms,true,color,light),originalFormat=render(newPrograms,false,color,light);
 let difference=0;for(let n=0;n<current.length;n++)difference=Math.max(difference,Math.abs(current[n]-originalFormat[n]));if(difference>1)throw Error('Compact formats change active channels: '+difference);
 tile(before,previous,i,name);tile(after,current,i,name);const start=(Math.floor(TH/2)*TW+TW/2)*4,oldCenter=previous.slice(start,start+3),newCenter=current.slice(start,start+3);
 if(name==='Gazon'&&!(newCenter[1]>newCenter[0]*1.5&&newCenter[1]<235))throw Error('Turf became white/neon');
 if(name==='Tribuna'&&luminance(newCenter)<=luminance(oldCenter))throw Error('Stands remain too dark');
 results.push('PASS production pipeline '+name+' RGB '+Array.from(oldCenter)+' -> '+Array.from(newCenter)+'; compact delta '+difference);
}
for(const scale of [.75,.5]){render(newPrograms,true,[40,110,45],.75,scale);results.push('PASS production pipeline '+Math.round(scale*100)+'% resolution');}
document.getElementById('before').src=before.toDataURL();document.getElementById('after').src=after.toDataURL();
