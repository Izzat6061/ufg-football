// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Exercise the actual mobile shader's pitch branch, not just shader linking.
(() => {
 const p=gl.createProgram();
 gl.attachShader(p,compile(gl.VERTEX_SHADER,source(SOURCES['simple.vert'],false,true)));
 gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(SOURCES['mobile.frag'],false,true)));
 gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error('Pitch shader link');
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);gl.useProgram(p);
 const buffer=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array([-1,-1,-30,3,-1,-30,-1,3,-30]),gl.STATIC_DRAW);
 const pos=gl.getAttribLocation(p,'position');gl.enableVertexAttribArray(pos);gl.vertexAttribPointer(pos,3,gl.FLOAT,false,0,0);
 for(const [name,value] of [['normal',[0,0,1]],['texcoord',[.5,.5,0]],['tangent',[1,0,0]],['bitangent',[0,1,0]]]){
  const at=gl.getAttribLocation(p,name);if(at>=0){gl.disableVertexAttribArray(at);gl.vertexAttrib3f(at,...value);}
 }
 const identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1],projection=identity.slice();projection[10]=0;
 for(const [name,m] of [['modelMatrix',identity],['viewMatrix',identity],['projectionMatrix',projection]])gl.uniformMatrix4fv(gl.getUniformLocation(p,name),false,m);
 gl.uniform3f(gl.getUniformLocation(p,'materialbools'),0,0,0);
 gl.uniform3f(gl.getUniformLocation(p,'materialparams'),0,0,0);
 gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),0,0);
 gl.uniform1i(gl.getUniformLocation(p,'map_albedo'),0);
 const tex=gl.createTexture();gl.activeTexture(gl.TEXTURE0);gl.bindTexture(gl.TEXTURE_2D,tex);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 gl.canvas.width=2;gl.canvas.height=2;gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.viewport(0,0,2,2);
 gl.disable(gl.DEPTH_TEST);gl.disable(gl.BLEND);gl.disable(gl.CULL_FACE);
 function pixel(rgb,pitch){
  gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([...rgb,255]));
  gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),pitch);gl.drawArrays(gl.TRIANGLES,0,6);
  const out=new Uint8Array(4);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,out);return [...out.slice(0,3)];
 }
 const grass=pixel([27,55,7],1),ordinary=pixel([27,55,7],0),white=pixel([210,210,210],1);
 const decode=c=>c<=.04045?c/12.92:Math.pow((c+.055)/1.055,2.4);
 const encode=c=>c<=.0031308?c*12.92:1.055*Math.pow(c,1/2.4)-.055;
 const neutralLight=(.76+.24*.9/Math.hypot(-.35,.25,.9))*(1-.14);
 const expectedGrass=[27,55,7].map(c=>Math.round(encode(decode(c/255)*neutralLight)*255));
 if(grass.some((v,i)=>Math.abs(v-expectedGrass[i])>2))throw Error('Pitch has non-neutral colour overlay: '+grass+' expected '+expectedGrass);
 if(ordinary[2]<=grass[2]+5)throw Error('Pitch fog exclusion not isolated by material');
 if(Math.max(...white)-Math.min(...white)>1||white[0]<200)throw Error('Pitch white markings tinted');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Pitch material GL error');
 results.push('PASS mobile pitch albedo RGB '+grass+'; no blue fog/tint, white lines neutral '+white);
 const shift=identity.slice(),viewShift=identity.slice();shift[12]=5.5;viewShift[12]=-5.5;
 gl.uniformMatrix4fv(gl.getUniformLocation(p,'modelMatrix'),false,shift);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,viewShift);
 const otherLane=pixel([27,55,7],1),otherWhite=pixel([210,210,210],1);
 if(Math.abs(otherLane[1]-grass[1])<6||Math.abs(otherWhite[0]-white[0])>1)throw Error('Mower response missing or affecting chalk: '+otherLane+'/'+grass);
 gl.uniformMatrix4fv(gl.getUniformLocation(p,'modelMatrix'),false,identity);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,identity);
 results.push('PASS actual mower shader: adjacent 5.5m lanes have neutral light response, grass G '+grass[1]+'/'+otherLane[1]+', chalk unchanged '+white[0]+'/'+otherWhite[0]);
 const texcoord=gl.getAttribLocation(p,'texcoord');
 const plainConcrete=pixel([210,210,210],0);
 gl.vertexAttrib3f(texcoord,.5,.5,-101.5);
 const occludedConcrete=pixel([210,210,210],0),untouchedPitch=pixel([210,210,210],1);
 if(occludedConcrete[0]>=plainConcrete[0]-25||Math.max(...occludedConcrete)-Math.min(...occludedConcrete)>5)throw Error('Baked neutral tribune AO missing: '+occludedConcrete+'/'+plainConcrete);
 if(Math.abs(untouchedPitch[0]-white[0])>1)throw Error('Tribune AO affects pitch');
 gl.vertexAttrib3f(texcoord,.5,.5,0);
 results.push('PASS actual static tribune AO shader: concrete '+plainConcrete+'/'+occludedConcrete+', pitch isolated, no additional sampler');
 // Exercise V12's actual filtered normal-detail branch, not only its flat path.
 const normalTex=gl.createTexture();gl.activeTexture(gl.TEXTURE1);gl.bindTexture(gl.TEXTURE_2D,normalTex);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.REPEAT);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.REPEAT);
 const grain=new Uint8Array(16*16*4);for(let i=0;i<256;i++){grain[i*4]=118+(i%5)*5;grain[i*4+1]=120+(i%7)*3;grain[i*4+2]=255;grain[i*4+3]=255;}
 gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,16,16,0,gl.RGBA,gl.UNSIGNED_BYTE,grain);
 gl.uniform1i(gl.getUniformLocation(p,'map_normal'),1);gl.uniform3f(gl.getUniformLocation(p,'materialbools'),1,0,0);gl.activeTexture(gl.TEXTURE0);
 gl.canvas.width=64;gl.canvas.height=64;gl.viewport(0,0,64,64);
 const dry=pixel([27,55,7],1),neutral=pixel([210,210,210],1);
 if(dry.some((v,i)=>Math.abs(v-grass[i])>3))throw Error('Normal detail introduced colour bias: '+dry);
 if(Math.max(...neutral)-Math.min(...neutral)>1)throw Error('Normal detail tinted white pitch lines');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Filtered turf normal branch GL error');
 results.push('PASS V12 dry turf normal branch RGB '+dry+'; neutral white '+neutral+'; zero GL errors');
 gl.uniform3f(gl.getUniformLocation(p,'materialbools'),0,0,0);gl.deleteTexture(normalTex);gl.canvas.width=2;gl.canvas.height=2;gl.viewport(0,0,2,2);
 // Front-row billboard slots must disappear only where native 3D fans exist.
 gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
 const half=(4/6)/.5172/2;
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array([-half,0,0,half,0,0,half,0,2.2,-half,0,0,half,0,2.2,-half,0,2.2]),gl.STATIC_DRAW);
 gl.vertexAttrib3f(gl.getAttribLocation(p,'normal'),0,-1,0);
 const cardUV=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,cardUV);
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array([0,1,0,1,1,0,1,0,0,0,1,0,1,0,0,0,0,0]),gl.STATIC_DRAW);
 gl.vertexAttribPointer(texcoord,3,gl.FLOAT,false,0,0);gl.enableVertexAttribArray(texcoord);
 const upright=[1,0,0,0,0,0,0,0,0,1,0,0,0,0,0,1];
 gl.uniformMatrix4fv(gl.getUniformLocation(p,'projectionMatrix'),false,upright);
 gl.uniform2f(gl.getUniformLocation(p,'crowdparams'),1,0);
 gl.uniform1f(gl.getUniformLocation(p,'pitchsurface'),0);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.SRGB8_ALPHA8,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([255,255,255,255]));
 
 function slot(x,y,columns){
  const m=identity.slice(),v=identity.slice();m[12]=x;m[13]=y;v[12]=-x;v[13]=-y;v[14]=-1;
  gl.uniformMatrix4fv(gl.getUniformLocation(p,'modelMatrix'),false,m);gl.uniformMatrix4fv(gl.getUniformLocation(p,'viewMatrix'),false,v);
  gl.uniform1f(gl.getUniformLocation(p,'crowddetailcolumns'),columns);gl.clearColor(1,0,1,1);gl.clear(gl.COLOR_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,3);
  const out=new Uint8Array(4);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,out);return out[1]<5;
 }
 if(!slot(17,44.8,4)||!slot(-17,45.6,4)||!slot(19-2/3,44.8,2)||!slot(19,44.8,3)||slot(19,44.8,4)||slot(25,44.8,4)||slot(17,46.4,4)||slot(17,44.8,0))throw Error('Incorrect interleaved native crowd replacement seat');
 results.push('PASS crowd LOD: exact native seats replaced at all three tiers, interleaved female/rear/other-sector seats retained');
 gl.disableVertexAttribArray(texcoord);gl.deleteBuffer(cardUV);gl.deleteTexture(tex);gl.deleteBuffer(buffer);gl.deleteVertexArray(vao);gl.deleteProgram(p);
})();
