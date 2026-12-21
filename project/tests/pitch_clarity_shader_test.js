// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Exact shader plus real photo, desktop SwiftShader; no phone FPS measurement.
(() => {
 const fragment=SOURCES['mobile.frag'],helper=fragment.match(/float pitchFootprint\(vec2 uv\)\{[\s\S]*?\n\}/)[0];
 const vertex=`#version 300 es
 precision highp float;
 void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);}`;
 function program(v,f){const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,v));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,f));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;}
 gl.canvas.width=64;gl.canvas.height=64;gl.viewport(0,0,64,64);gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);gl.disable(gl.CULL_FACE);gl.disable(gl.SCISSOR_TEST);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const probe=program(vertex,'#version 300 es\nprecision highp float;uniform mat2 jacobian;uniform float pitchdetailanisotropy;out vec4 stdout;\n'+helper+'\nvoid main(){float f=pitchFootprint(jacobian*gl_FragCoord.xy);stdout=vec4(f,1.-smoothstep(.085,.26,f),1.-smoothstep(.035,.12,f*2.75),1.);}');
 const fbo=gl.createFramebuffer(),target=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,target);gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA32F,64,64,0,gl.RGBA,gl.FLOAT,null);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);gl.bindFramebuffer(gl.FRAMEBUFFER,fbo);gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0,gl.TEXTURE_2D,target,0);gl.drawBuffers([gl.COLOR_ATTACHMENT0]);
 if(gl.checkFramebufferStatus(gl.FRAMEBUFFER)!==gl.FRAMEBUFFER_COMPLETE)throw Error('Clarity probe framebuffer');
 const smooth=(a,b,x)=>{let t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t);};
 let cases=0,error=0;
 for(const j of [[.005,0,0,.005],[.003,0,0,.3],[.01,.04,.02,.12],[.5,0,0,.5]])for(const angle of [0,.3,1.2,2.4])for(const cap of [1,2,4,8,16]){
  const [a,b,c,d]=j,co=Math.cos(angle),si=Math.sin(angle),m=[co*a-si*c,co*c+si*a,co*b-si*d,co*d+si*b];
  gl.useProgram(probe);gl.uniformMatrix2fv(gl.getUniformLocation(probe,'jacobian'),false,m);gl.uniform1f(gl.getUniformLocation(probe,'pitchdetailanisotropy'),cap);gl.drawArrays(gl.TRIANGLES,0,3);const out=new Float32Array(4);gl.readPixels(30,30,1,1,gl.RGBA,gl.FLOAT,out);
  // Independent singular values, unlike the shader's trace/determinant formula.
  const u=Math.hypot(a+d,c-b),v=Math.hypot(a-d,c+b),major=(u+v)/2,minor=Math.abs(u-v)/2;
  const footprint=Math.max(minor,major/cap),expected=[footprint,1-smooth(.085,.26,footprint),1-smooth(.035,.12,footprint*2.75)];
  expected.forEach((value,i)=>{error=Math.max(error,Math.abs(value-out[i]));if(Math.abs(value-out[i])>.0006)throw Error('UV footprint mismatch '+JSON.stringify({j,angle,cap,expected,out:[...out]}));});cases++;
 }
 results.push('PASS exact GLSL UV footprint: '+cases+' rotated/sheared/isotropic/oblique cases, 1/2/4/8/16x filtering, scaled micro fade; max float error '+error.toExponential(2));
 gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.deleteFramebuffer(fbo);gl.deleteTexture(target);gl.deleteProgram(probe);
 const materialVertex=`#version 300 es
 precision highp float;precision highp int;
 out vec4 frag_position;out vec3 frag_normal;out vec3 frag_texcoord;out vec3 frag_tangent;out vec3 frag_bitangent;out vec3 frag_world_position;flat out uint frag_crowd_seed;flat out vec2 frag_crowd_shirt_band;flat out vec3 frag_crowd_atlas;out float frag_local_height;
 uniform mat2 jacobian;
 void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(p,0.,1.);vec2 uv=jacobian*((p*.5+.5)*64.);frag_world_position=vec3(uv*vec2(105.,68.)/80.,0.);frag_position=vec4(p,-30.,1.);frag_normal=vec3(0,0,1);frag_texcoord=vec3(.5,.5,0.);frag_tangent=vec3(1,0,0);frag_bitangent=vec3(0,1,0);frag_crowd_atlas=vec3(2,0,0);frag_crowd_seed=0u;frag_crowd_shirt_band=vec2(0);frag_local_height=0.;}`;
 const p=program(materialVertex,source(fragment,false,true));gl.useProgram(p);
 const bytes=Uint8Array.from(atob(SOURCES['pitch.photo.bgra']),c=>c.charCodeAt(0));
 let luminance=0;const decode=x=>x<=.04045?x/12.92:Math.pow((x+.055)/1.055,2.4);
 for(let i=0;i<bytes.length;i+=4){let b=bytes[i];bytes[i]=bytes[i+2];bytes[i+2]=b;luminance+=decode(bytes[i]/255)*.2126+decode(bytes[i+1]/255)*.7152+decode(bytes[i+2]/255)*.0722;}
 const normalization=65536/luminance,photo=gl.createTexture();gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,photo);gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,256,256,0,gl.RGBA,gl.UNSIGNED_BYTE,bytes);gl.generateMipmap(gl.TEXTURE_2D);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.REPEAT);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.REPEAT);
 const ae=gl.getExtension('EXT_texture_filter_anisotropic'),aniso=ae?Math.min(16,gl.getParameter(ae.MAX_TEXTURE_MAX_ANISOTROPY_EXT)):1;if(ae)gl.texParameterf(gl.TEXTURE_2D,ae.TEXTURE_MAX_ANISOTROPY_EXT,aniso);
 const albedo=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,albedo);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 const identity=new Float32Array([1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,identity);gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);gl.uniform1i(gl.getUniformLocation(p,'map_pitchdetail'),1);gl.uniform1f(gl.getUniformLocation(p,'pitchdetailanisotropy'),aniso);
 const black=gl.createTexture();gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,black);gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([0,0,0,255]));gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 function draw(rgb,j,enabled,pitch=1,detailTexture=photo){gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),pitch);gl.uniform2f(gl.getUniformLocation(p,'pitchdetailparams'),enabled?normalization:0,80);gl.uniformMatrix2fv(gl.getUniformLocation(p,'jacobian'),false,j);gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,detailTexture);gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,albedo);gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([...rgb,255]));gl.drawArrays(gl.TRIANGLES,0,3);const out=new Uint8Array(64*64*4);gl.readPixels(0,0,64,64,gl.RGBA,gl.UNSIGNED_BYTE,out);return out;}
 const difference=(a,b)=>{let sum=0,max=0;for(let i=0;i<a.length;i++){let d=Math.abs(a[i]-b[i]);max=Math.max(max,d);sum+=d;}return {mean:sum/a.length,max};};
 const near=[.005,0,0,.005],oblique=[.003,0,0,.18],far=[.5,0,0,.5];
 const flat=draw([27,55,7],near,false),detail=draw([27,55,7],near,true),nearDelta=difference(flat,detail);
 if(nearDelta.max<2||nearDelta.mean<.2||nearDelta.mean>8)throw Error('Photo grass missing/excessive: '+JSON.stringify(nearDelta));
 const obliqueDelta=difference(draw([27,55,7],oblique,false),draw([27,55,7],oblique,true));if(aniso>=4&&obliqueDelta.max<1)throw Error('Oblique grass lost detail');
 // Hold the existing grading/mower path constant; isolate only the photo content.
 const farDelta=difference(draw([27,55,7],far,true,1,black),draw([27,55,7],far,true));if(farDelta.max!==0)throw Error('Distant photo detail must fully fade');
 const chalkDelta=difference(draw([210,210,210],near,true,1,black),draw([210,210,210],near,true));if(chalkDelta.max>0)throw Error('Photo changed markings');
 const otherDelta=difference(draw([27,55,7],near,false,0),draw([27,55,7],near,true,0));if(otherDelta.max!==0)throw Error('Detail leaked onto other materials');
 // Test the actual full material grade independently of its photographic detail.
 // A unit-height neutral photo removes texture variance, retaining grade/mower.
 const flatDetail=gl.createTexture();gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,flatDetail);
 const encode=x=>x<=.0031308?x*12.92:1.055*Math.pow(x,1/2.4)-.055,unit=Math.round(encode(1/normalization)*255);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([unit,unit,unit,255]));gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 const neutralGrass=draw([60,99,39],near,false,1,flatDetail),warmGrass=draw([60,99,39],near,true,1,flatDetail);
 const meanChannel=(pixels,c)=>{let value=0;for(let i=c;i<pixels.length;i+=4)value+=pixels[i];return value/(pixels.length/4);};
 const oldG=meanChannel(neutralGrass,1),newG=meanChannel(warmGrass,1),oldB=meanChannel(neutralGrass,2),newB=meanChannel(warmGrass,2);
 const oldR=meanChannel(neutralGrass,0),newR=meanChannel(warmGrass,0);
 const oldChroma=oldG-oldR,newChroma=newG-newR; // green/red excess, not total yellow/blue saturation
 if(newR<oldR+5||newG<oldG*.94||newG>oldG*1.04||newB<oldB*.70||newB>oldB*1.10||newChroma>oldChroma*.90)throw Error('Natural foliage grade missing/excessive '+JSON.stringify({oldR,newR,oldG,newG,oldB,newB,oldChroma,newChroma}));
 const chalk=draw([210,210,210],near,true),chalkR=meanChannel(chalk,0),chalkG=meanChannel(chalk,1),chalkB=meanChannel(chalk,2);
 if(Math.max(chalkR,chalkG,chalkB)-Math.min(chalkR,chalkG,chalkB)>1||chalkR<225)throw Error('Chalk must stay crisp neutral white '+[chalkR,chalkG,chalkB]);
 for(let i=3;i<warmGrass.length;i+=4)if(warmGrass[i]!==255||chalk[i]!==255)throw Error('Turf/chalk alpha changed');
 results.push('PASS natural mown-turf grade: reduced neon chroma and raised source-red balance; grass G '+oldG.toFixed(2)+' -> '+newG.toFixed(2)+', B '+oldB.toFixed(2)+' -> '+newB.toFixed(2)+'; crisp neutral chalk '+chalkR.toFixed(2)+'/'+chalkG.toFixed(2)+'/'+chalkB.toFixed(2)+', opacity exact');
 results.push('PASS full material with actual grass photo: near mean delta '+nearDelta.mean.toFixed(3)+', oblique '+obliqueDelta.mean.toFixed(3)+' at '+aniso+'x; far fade exact, white markings and non-pitch materials byte-identical');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Clarity GL error');gl.deleteProgram(p);gl.deleteTexture(photo);gl.deleteTexture(black);gl.deleteTexture(flatDetail);gl.deleteTexture(albedo);gl.deleteVertexArray(vao);
})();
