// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Isolate the gamma approximation on the current material shader.
(() => {
 const current=SOURCES['mobile.frag'];
 const oldGamma=SOURCES['mobile.previous.frag'].match(/#ifdef UFG_LINEAR_OUTPUT[\s\S]*?#endif/)[0];
 const prior=current.replace(/#ifdef UFG_LINEAR_OUTPUT[\s\S]*?#endif/,oldGamma);
 const withoutGamma=s=>s.replace(/#ifdef UFG_LINEAR_OUTPUT[\s\S]*?#endif/,'GAMMA').replace(/\r/g,'');
 if(withoutGamma(prior)!==withoutGamma(current))throw Error('Mobile material/crowd path changed outside gamma');
 let maximum=0,at=0;
 for(let n=0;n<=1000000;n++){
  const x=n/1000000,s1=Math.sqrt(x),s2=Math.sqrt(s1),s3=Math.sqrt(s2);
  const a=x<=.0031308?x*12.92:1.055*Math.pow(x,1/2.4)-.055;
  const b=x<=.0031308?x*12.92:.662002687*s1+.684122060*s2-.323583601*s3-.022541147*x;
  if(Math.abs(a-b)>maximum){maximum=Math.abs(a-b);at=x;}
 }
 if(maximum>=.000970)throw Error('Gamma error exceeds documented bound: '+maximum);
 results.push('PASS gamma 1,000,001 linear values: max error '+maximum.toFixed(9)+' at '+at+' (<0.248 of one 8-bit level)');
 const vert=`#version 300 es
 precision highp float;precision highp int;
 out vec4 frag_position;out vec3 frag_normal;out vec3 frag_texcoord;out vec3 frag_tangent;out vec3 frag_bitangent;out vec3 frag_world_position;flat out uint frag_crowd_seed;flat out vec2 frag_crowd_shirt_band;flat out vec3 frag_crowd_atlas;out float frag_local_height;
 uniform float concrete;
 void main(){vec2 p=vec2((gl_VertexID==1)?3.0:-1.0,(gl_VertexID==2)?3.0:-1.0);gl_Position=vec4(p,0.,1.);frag_position=vec4(p*8.,-30.,1.);frag_normal=vec3(0.,0.,1.);frag_texcoord=vec3(p*.5+.5,concrete);frag_tangent=vec3(1.,0.,0.);frag_bitangent=vec3(0.,1.,0.);frag_world_position=vec3(p.x*52.5,50.+p.y*10.,2.);frag_crowd_atlas=vec3(2,0,0);frag_crowd_seed=17u;frag_crowd_shirt_band=vec2(.1,.8);frag_local_height=.5;}`;
 gl.canvas.width=1024;gl.canvas.height=64;gl.viewport(0,0,1024,64);gl.bindFramebuffer(gl.FRAMEBUFFER,null);
 gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);gl.disable(gl.CULL_FACE);gl.disable(gl.SCISSOR_TEST);gl.depthMask(false);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const tex=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,tex);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.REPEAT);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.REPEAT);
 const data=new Uint8Array(256*64*4);for(let y=0;y<64;y++)for(let x=0;x<256;x++){const i=(y*256+x)*4;data[i]=x;data[i+1]=(x*7+y*3)%256;data[i+2]=(x*13+y)%256;data[i+3]=x%9===0?0:255;}
 gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,256,64,0,gl.RGBA,gl.UNSIGNED_BYTE,data);
 const identity=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);
 const scenarios=[['ordinary',0,0,0,0],['pitch',1,0,0,0],['player',0,1,0,0],['concrete',0,0,0,-101.5],['crowd atlas',0,0,1,0],['3D crowd',0,0,2,0]];
 let comparisons=0;
 for(const gamma of [false,true]){
  const programs=[prior,current].map(fragment=>{const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,vert));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(fragment,false,gamma)));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;});
  for(const [name,pitch,skin,crowd,concrete]of scenarios){
   const pixels=programs.map(p=>{gl.useProgram(p);gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),pitch);gl.uniform1f(gl.getUniformLocation(p,'playerskin'),skin);gl.uniform1f(gl.getUniformLocation(p,'concrete'),concrete);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,identity);gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),crowd,3.5);gl.uniform1f(gl.getUniformLocation(p,'crowdenergy'),.7);gl.uniform1f(gl.getUniformLocation(p,'crowddetailcolumns'),0);gl.uniform3f(gl.getUniformLocation(p,'crowdhomeprimary'),.7,.1,.2);gl.uniform3f(gl.getUniformLocation(p,'crowdhomesecondary'),.1,.3,.7);gl.uniform3f(gl.getUniformLocation(p,'crowdawayprimary'),.1,.6,.3);gl.uniform3f(gl.getUniformLocation(p,'crowdawaysecondary'),.8,.7,.1);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,3);const out=new Uint8Array(1024*64*4);gl.readPixels(0,0,1024,64,gl.RGBA,gl.UNSIGNED_BYTE,out);return out;});
   let delta=0;for(let i=0;i<pixels[0].length;i++){delta=Math.max(delta,Math.abs(pixels[0][i]-pixels[1][i]));if(i%4===3&&pixels[0][i]!==pixels[1][i])throw Error('Alpha/masking changed');comparisons++;}
   if(delta>(gamma?1:0))throw Error('Mobile shader '+name+' changed by '+delta+' levels');
   results.push('PASS full mobile shader '+name+' '+(gamma?'shader gamma':'hardware gamma')+': max 8-bit delta '+delta+', identical alpha');
  }
  programs.forEach(p=>gl.deleteProgram(p));
 }
 if(gl.getError()!==gl.NO_ERROR)throw Error('Gamma equivalence GL error');
 gl.deleteTexture(tex);gl.deleteVertexArray(vao);
 results.push('PASS '+comparisons+' output channels compared; complete overlapping crowd material code unchanged');
})();
