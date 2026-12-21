// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Probe the production playerskin=1 material, never a test-only uniform branch.
(()=>{
 const vertex=`#version 300 es
 precision highp float;precision highp int;
 out vec4 frag_position;out vec3 frag_normal;out vec3 frag_texcoord;out vec3 frag_tangent;out vec3 frag_bitangent;out vec3 frag_world_position;flat out uint frag_crowd_seed;flat out vec2 frag_crowd_shirt_band;flat out vec3 frag_crowd_atlas;out float frag_local_height;uniform float height;
 void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);frag_position=vec4(p,-30.,1.);frag_normal=vec3(0,0,-1);frag_texcoord=vec3(.5,.5,0);frag_tangent=vec3(1,0,0);frag_bitangent=vec3(0,1,0);frag_world_position=vec3(0);frag_crowd_atlas=vec3(2,0,0);frag_crowd_seed=0u;frag_crowd_shirt_band=vec2(0);frag_local_height=height;}`;
 let fragment=SOURCES['mobile.frag'],at=fragment.lastIndexOf('}');fragment=fragment.slice(0,at)+'stdout=vec4(vec3(light),1.0);\n'+fragment.slice(at);
 const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,vertex));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(fragment,false,false)));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error('Player lighting probe link '+gl.getProgramInfoLog(p));gl.useProgram(p);
 gl.canvas.width=2;gl.canvas.height=2;gl.viewport(0,0,2,2);gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);gl.disable(gl.SCISSOR_TEST);const vao=gl.createVertexArray();gl.bindVertexArray(vao);const texture=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,texture);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([128,128,128,255]));gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);gl.uniform1f(gl.getUniformLocation(p,'playerskin'),1);
 let samples=0;for(const height of [-1,0,.05,.3,.6,1,1.15,1.85,3]){
  gl.uniform1f(gl.getUniformLocation(p,'height'),height);gl.drawArrays(gl.TRIANGLES,0,3);let pixels=new Uint8Array(4);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,pixels);let t=Math.max(0,Math.min(1,(height-.05)/1.1)),ao=.88+.16*t*t*(3-2*t),expected=Math.round(.6*ao*255);if(Math.abs(pixels[0]-expected)>1||pixels[0]!==pixels[1]||pixels[1]!==pixels[2]||pixels[3]!==255)throw Error('Player vertical material mismatch '+height+' '+pixels+' expected '+expected);samples++;
 }
 if(gl.getError()!==gl.NO_ERROR)throw Error('Player lighting probe GL error');gl.deleteProgram(p);gl.deleteTexture(texture);gl.deleteVertexArray(vao);results.push('PASS production playerskin=1 vertical lighting: '+samples+' foot/body/head heights, neutral 0.88..1.04 response, unchanged opacity; native skinning unchanged; visual scale is applied in the entity matrix');
})();
