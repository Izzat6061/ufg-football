// UFG_MODIFIED_NOTICE: Execute pre/post optimisation materials and real VAT vertex shader, 2026-10-18.
(()=>{
 const vert=`#version 300 es
 precision highp float;precision highp int;uniform mat2 jacobian;
 out vec4 frag_position;out vec3 frag_normal;out vec3 frag_texcoord;out vec3 frag_tangent;out vec3 frag_bitangent;out vec3 frag_world_position;
 flat out uint frag_crowd_seed;flat out vec2 frag_crowd_shirt_band;flat out vec3 frag_crowd_atlas;out float frag_local_height;
 void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);
 vec2 uv=jacobian*((p*.5+.5)*64.);frag_world_position=vec3(uv*vec2(105.,68.)/80.,0.);frag_position=vec4(p,-30.,1.);
 frag_normal=vec3(0,0,1);frag_texcoord=vec3(.5,.5,0.);frag_tangent=vec3(1,0,0);frag_bitangent=vec3(0,1,0);
 frag_crowd_seed=0u;frag_crowd_shirt_band=vec2(0);frag_crowd_atlas=vec3(0);frag_local_height=0.;}`;
 function program(v,f,varyings){const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,v));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,f));if(varyings)gl.transformFeedbackVaryings(p,varyings,gl.INTERLEAVED_ATTRIBS);gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;}
 gl.canvas.width=64;gl.canvas.height=64;gl.viewport(0,0,64,64);gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);gl.disable(gl.SCISSOR_TEST);gl.disable(gl.CULL_FACE);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const bytes=Uint8Array.from(atob(SOURCES['pitch.photo.bgra']),c=>c.charCodeAt(0));let sum=0;
 const srgb=x=>x<=.04045?x/12.92:Math.pow((x+.055)/1.055,2.4);
 for(let i=0;i<bytes.length;i+=4){const b=bytes[i];bytes[i]=bytes[i+2];bytes[i+2]=b;sum+=srgb(bytes[i]/255)*.2126+srgb(bytes[i+1]/255)*.7152+srgb(bytes[i+2]/255)*.0722;}
 const photo=gl.createTexture();gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,photo);gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,256,256,0,gl.RGBA,gl.UNSIGNED_BYTE,bytes);gl.generateMipmap(gl.TEXTURE_2D);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.REPEAT);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.REPEAT);
 const ae=gl.getExtension('EXT_texture_filter_anisotropic'),aniso=ae?Math.min(16,gl.getParameter(ae.MAX_TEXTURE_MAX_ANISOTROPY_EXT)):1;if(ae)gl.texParameterf(gl.TEXTURE_2D,ae.TEXTURE_MAX_ANISOTROPY_EXT,aniso);
 const albedo=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,albedo);gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([40,100,30,255]));gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 const identity=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
 const programs=[SOURCES['mobile.v20_9.frag'],SOURCES['mobile.frag']].map(f=>program(vert,source(f,false,true)));
 let cases=0,maximum=0;
 for(const scale of [.002,.005,.01,.02,.035,.05,.1,.25])for(const ratio of [.2,1,5])for(const angle of [0,.7]){
  const c=Math.cos(angle),s=Math.sin(angle),j=[scale*c,scale*s,-scale*ratio*s,scale*ratio*c];
  const pixels=programs.map(p=>{gl.useProgram(p);gl.uniformMatrix2fv(gl.getUniformLocation(p,'jacobian'),false,j);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,identity);gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),1);gl.uniform2f(gl.getUniformLocation(p,'pitchdetailparams'),65536/sum,80);gl.uniform1f(gl.getUniformLocation(p,'pitchdetailanisotropy'),aniso);gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);gl.uniform1i(gl.getUniformLocation(p,'map_pitchdetail'),1);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,3);const a=new Uint8Array(64*64*4);gl.readPixels(0,0,64,64,gl.RGBA,gl.UNSIGNED_BYTE,a);return a;});
  for(let i=0;i<pixels[0].length;i++){maximum=Math.max(maximum,Math.abs(pixels[0][i]-pixels[1][i]));if(i%4===3&&pixels[0][i]!==pixels[1][i])throw Error('Pitch alpha changed');}cases++;
 }
 // The user requested a new natural turf appearance. Bound that intentional
 // colour/detail change against the immutable delivered 20.15 shader.
 if(maximum<5||maximum>40)throw Error('Requested turf grade missing/excessive: '+maximum+' 8-bit levels');
 results.push('PASS requested natural turf versus delivered 20.15: '+cases+' real-photo/filter/rotation scenarios, bounded 8-bit appearance change '+maximum+', identical alpha; full source resolution and filtering retained. Lossless material specialization is tested separately.');
 programs.forEach(p=>gl.deleteProgram(p));gl.deleteTexture(photo);gl.deleteTexture(albedo);
 // Real production crowd vertex shader: one instanced draw must produce the
 // exact same VAT samples/world transforms as sixteen individual draws.
 const p=program(source(SOURCES['simple.vert'],false,false),'#version 300 es\nprecision highp float;out vec4 stdout;void main(){stdout=vec4(1);}', ['frag_world_position']);gl.useProgram(p);
 const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array([0,0,0,0,0,1,0,0,1]),gl.STATIC_DRAW);
 for(const [name,offset] of [['position',0],['normal',12],['texcoord',24]]){const loc=gl.getAttribLocation(p,name);if(loc>=0){gl.enableVertexAttribArray(loc);gl.vertexAttribPointer(loc,3,gl.FLOAT,false,36,offset);}}
 const vat=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,vat);const values=new Float32Array(1024*64*4);
 for(let row=0;row<64;row++)for(let x=0;x<1024;x++){const i=(row*1024+x)*4;values[i]=.5+Math.sin(row*.3)*.03;values[i+1]=.6+Math.cos(row*.2)*.1;values[i+2]=.4;values[i+3]=1;}
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA32F,1024,64,0,gl.RGBA,gl.FLOAT,values);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);gl.uniform1i(gl.getUniformLocation(p,'map_normal'),0);
 gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,identity);gl.uniformMatrix4fv(gl.getUniformLocation(p,'projectionMatrix'),false,identity);
 const matrices=Array.from({length:16},(_,i)=>{const a=i*.07,c=Math.cos(a),s=Math.sin(a);return [c,s,0,0,-s,c,0,0,0,0,1,0,-20+i*2,44.8,1+i*.03,1];});
 const columns=new Float32Array(matrices.flatMap(m=>[...m.slice(0,3),...m.slice(4,7),...m.slice(8,11),...m.slice(12,15)]));gl.uniform3fv(gl.getUniformLocation(p,'crowdInstanceColumns[0]'),columns);
 const feedback=gl.createTransformFeedback();gl.bindTransformFeedback(gl.TRANSFORM_FEEDBACK,feedback);
 const capture=gl.createBuffer();gl.bindBuffer(gl.TRANSFORM_FEEDBACK_BUFFER,capture);gl.bufferData(gl.TRANSFORM_FEEDBACK_BUFFER,16*3*4,gl.DYNAMIC_READ);
 gl.enable(gl.RASTERIZER_DISCARD);let checked=0,maxWorldDelta=0;
 for(const time of [0,.1,.9,1.3,2.4,4.8,11.5,31.7])for(const energy of [0,1]){
  gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),2,time);gl.uniform1f(gl.getUniformLocation(p,'crowdenergy'),energy);
  const outputs=[];for(const instanced of [false,true]){
   gl.uniform1i(gl.getUniformLocation(p,'crowdinstancecount'),instanced?16:0);
   if(instanced){gl.bindBufferBase(gl.TRANSFORM_FEEDBACK_BUFFER,0,capture);gl.beginTransformFeedback(gl.POINTS);gl.drawArraysInstanced(gl.POINTS,0,1,16);gl.endTransformFeedback();}
   else for(let i=0;i<16;i++){gl.uniformMatrix4fv(gl.getUniformLocation(p,'modelMatrix'),false,matrices[i]);gl.bindBufferRange(gl.TRANSFORM_FEEDBACK_BUFFER,0,capture,i*12,12);gl.beginTransformFeedback(gl.POINTS);gl.drawArrays(gl.POINTS,0,1);gl.endTransformFeedback();}
   gl.bindBuffer(gl.TRANSFORM_FEEDBACK_BUFFER,capture);const a=new Float32Array(16*3);gl.getBufferSubData(gl.TRANSFORM_FEEDBACK_BUFFER,0,a);outputs.push(a);
  }
  for(let i=0;i<outputs[0].length;i++){maxWorldDelta=Math.max(maxWorldDelta,Math.abs(outputs[0][i]-outputs[1][i]));checked++;}
 }
 gl.disable(gl.RASTERIZER_DISCARD);if(gl.getError()!==gl.NO_ERROR)throw Error('Instancing equivalence GL error');if(maxWorldDelta>1e-5)throw Error('Crowd world/VAT changed '+maxWorldDelta);
 results.push('PASS production crowd VAT instancing: '+checked+' world-coordinate comparisons over 16 animated supporters / two energy states / eight times, max delta '+maxWorldDelta+'m; 16 geometry calls become 1');
 gl.bindTransformFeedback(gl.TRANSFORM_FEEDBACK,null);gl.deleteTransformFeedback(feedback);gl.deleteBuffer(capture);gl.deleteBuffer(b);gl.deleteTexture(vat);gl.deleteProgram(p);gl.deleteVertexArray(vao);
})();
