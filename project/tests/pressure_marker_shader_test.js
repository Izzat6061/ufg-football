// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile/rasterize exact native pressure shaders; no invented mock shader.
(()=>{
 const p=gl.createProgram();
 gl.attachShader(p,compile(gl.VERTEX_SHADER,SOURCES['pressure.vert']));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,SOURCES['pressure.frag']));
 gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));gl.useProgram(p);
 const identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];
 for(const name of ['projectionMatrix','viewMatrix'])gl.uniformMatrix4fv(gl.getUniformLocation(p,name),false,identity);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);
 const corners=[-1,-1,1,-1,1,1,-1,-1,1,1,-1,1],vertices=[];
 for(let id=0;id<2;id++)for(let i=0;i<6;i++){const x=corners[i*2],y=corners[i*2+1];vertices.push((id? .5:-.5)+x*.45,y*.8,0,x,y,...(id?[1,.79,.18]:[.12,.90,.44]));}
 gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(vertices),gl.STATIC_DRAW);
 for(const [index,n,offset]of [[0,3,0],[1,2,12],[2,3,20]]){gl.enableVertexAttribArray(index);gl.vertexAttribPointer(index,n,gl.FLOAT,false,32,offset);}
 gl.canvas.width=128;gl.canvas.height=64;gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.viewport(0,0,128,64);gl.disable(gl.CULL_FACE);gl.disable(gl.DEPTH_TEST);gl.disable(gl.SCISSOR_TEST);gl.disable(gl.BLEND);
 gl.clearColor(0,0,0,1);gl.clear(gl.COLOR_BUFFER_BIT);
 const texture=gl.createTexture();gl.activeTexture(gl.TEXTURE7);gl.bindTexture(gl.TEXTURE_2D,texture);
 gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
 gl.texImage2D(gl.TEXTURE_2D,0,gl.R32F,128,64,0,gl.RED,gl.FLOAT,new Float32Array(128*64).fill(1));
 gl.uniform1i(gl.getUniformLocation(p,'sceneDepth'),7);
 function raster(depth){gl.uniform1i(gl.getUniformLocation(p,'useSceneDepth'),depth?1:0);gl.clear(gl.COLOR_BUFFER_BIT);gl.drawArrays(gl.TRIANGLES,0,12);const pixels=new Uint8Array(128*64*4);gl.readPixels(0,0,128,64,gl.RGBA,gl.UNSIGNED_BYTE,pixels);return pixels;}
 for(const depth of [false,true]){
  const pixels=raster(depth);let green=0,yellow=0;
  for(let i=0;i<pixels.length;i+=4){if(pixels[i+1]>180&&pixels[i]<60)green++;if(pixels[i]>240&&pixels[i+1]>180)yellow++;}
  if(green<80||yellow<80)throw Error('Primary/helper marker missing '+green+'/'+yellow);
  for(const x of [32,96])if(pixels[(32*128+x)*4+1]!==0)throw Error('Marker filled player centre instead of ground ring');
 }
 gl.texImage2D(gl.TEXTURE_2D,0,gl.R32F,128,64,0,gl.RED,gl.FLOAT,new Float32Array(128*64).fill(.1));
 const hidden=raster(true);if(hidden.some((v,i)=>i%4!==3&&v!==0))throw Error('HDR marker drawn over nearer scene depth');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Pressure marker GL error');
 results.push('PASS actual pressure-marker raster: separate primary/helper, transparent centre, forward/HDR depth occlusion');
 gl.texImage2D(gl.TEXTURE_2D,0,gl.R32F,128,64,0,gl.RED,gl.FLOAT,new Float32Array(128*64).fill(1));
 for(let v=0;v<6;v++){vertices[v*8+5]=.14;vertices[v*8+6]=.86;vertices[v*8+7]=1;}
 gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(vertices),gl.STATIC_DRAW);
 const attack=raster(true);let cyan=0;for(let i=0;i<attack.length;i+=4)if(attack[i]<60&&attack[i+1]>180&&attack[i+2]>240)cyan++;
 if(cyan<80)throw Error('Attack cyan marker missing: '+cyan);
 results.push('PASS actual attack marker raster: turquoise selected player and transparent ring/chevron');
 gl.deleteTexture(texture);gl.deleteBuffer(b);gl.deleteVertexArray(vao);gl.deleteProgram(p);
})();
