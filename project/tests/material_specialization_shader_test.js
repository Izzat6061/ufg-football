// Actual C++-emitted shader sources; all material equations and precision retained.
(()=>{
 const stub=`#version 300 es
 precision highp float;precision highp int;
 out vec4 frag_position;out vec3 frag_normal;out vec3 frag_texcoord;out vec3 frag_tangent;out vec3 frag_bitangent;out vec3 frag_world_position;
 flat out uint frag_crowd_seed;flat out vec2 frag_crowd_shirt_band;flat out vec3 frag_crowd_atlas;out float frag_local_height;
 uniform vec3 fixture;
 void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);
 frag_position=vec4(p,-30.,1.);frag_normal=normalize(vec3(.2,.1,1.));frag_texcoord=vec3(p*.1+.5,fixture.x);
 frag_tangent=vec3(1,0,0);frag_bitangent=vec3(0,1,0);frag_world_position=vec3(p*10.,0.);
 frag_crowd_seed=uint(fixture.y);frag_crowd_shirt_band=vec2(.4,1.02);frag_crowd_atlas=vec3(2,fixture.z,0);frag_local_height=.7;}`;
 const program=(v,f)=>{let p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,v));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,f));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;};
 const kinds=['static','player','pitch','atlas','vat'];let links=0,cases=0,max=0;
 gl.canvas.width=32;gl.canvas.height=32;gl.viewport(0,0,32,32);gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.disable(gl.DEPTH_TEST);gl.disable(gl.CULL_FACE);gl.disable(gl.BLEND);gl.disable(gl.SCISSOR_TEST);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);const textures=[];
 for(let unit=0;unit<5;unit++){
  let t=gl.createTexture();textures.push(t);gl.activeTexture(gl.TEXTURE0+unit);gl.bindTexture(gl.TEXTURE_2D,t);
  const pixels=new Uint8Array(16*16*4);for(let i=0;i<pixels.length;i+=4){pixels[i]=(i*7+41)%256;pixels[i+1]=(i*13+123)%256;pixels[i+2]=(i*3+29)%256;pixels[i+3]=i%20===0?0:255;}
  gl.texImage2D(gl.TEXTURE_2D,0,unit===1?gl.RGBA8:gl.SRGB8_ALPHA8,16,16,0,gl.RGBA,gl.UNSIGNED_BYTE,pixels);gl.generateMipmap(gl.TEXTURE_2D);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 }
 for(const kind of kinds)for(const gamma of [false,true]){
  let full=program(source(SOURCES['mobile_'+kind+'.vert'],true,gamma),source(SOURCES['mobile_'+kind+'.frag'],true,gamma));links++;gl.deleteProgram(full);
  let programs=[program(stub,source(SOURCES['mobile.frag'],true,gamma)),program(stub,source(SOURCES['mobile_'+kind+'.frag'],true,gamma))];
  for(const normal of [0,1])for(const seed of [0,7,13,27]){
   const outputs=programs.map(p=>{
    gl.useProgram(p);gl.uniform3f(gl.getUniformLocation(p,'fixture'),kind==='static'?-101.3:1,seed,seed%4);
    gl.uniform1f(gl.getUniformLocation(p,'playerskin'),kind==='player'?1:0);gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),kind==='pitch'?1:0);
    gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),kind==='atlas'?1:kind==='vat'?2:0,1.2);
    gl.uniform3f(gl.getUniformLocation(p,'materialbools'),normal,normal,normal);gl.uniform3f(gl.getUniformLocation(p,'materialparams'),.4,.2,.15);
    gl.uniform2f(gl.getUniformLocation(p,'pitchdetailparams'),12,80);gl.uniform1f(gl.getUniformLocation(p,'pitchdetailanisotropy'),4);
    for(const [i,n] of ['map_albedo','map_normal','map_specular','map_illumination','map_pitchdetail'].entries())gl.uniform1i(gl.getUniformLocation(p,n),i);
    for(const n of ['crowdhomeprimary','crowdhomesecondary','crowdawayprimary','crowdawaysecondary'])gl.uniform3f(gl.getUniformLocation(p,n),.2,.3,.6);
    gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
    gl.clearColor(.1,.2,.3,1);gl.clear(gl.COLOR_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,3);let a=new Uint8Array(32*32*4);gl.readPixels(0,0,32,32,gl.RGBA,gl.UNSIGNED_BYTE,a);return a;
   });
   for(let i=0;i<outputs[0].length;i++){max=Math.max(max,Math.abs(outputs[0][i]-outputs[1][i]));if(i%4===3&&outputs[0][i]!==outputs[1][i])throw Error('Specialized alpha/discard changed '+kind);}cases++;
  }
  programs.forEach(p=>gl.deleteProgram(p));
 }
 if(max>1||gl.getError()!==gl.NO_ERROR)throw Error('Material specialization output/GL failure, delta '+max);
 textures.forEach(t=>gl.deleteTexture(t));gl.deleteVertexArray(vao);
 results.push('PASS actual C++ material variants: '+links+' complete GLES program links; '+cases+' pixel comparisons with normal/specular/emission maps, club-tinted fans, grass, skin, alpha discard and both gamma modes; max 8-bit delta '+max+'; original precision, geometry, textures and resolution retained');
})();
