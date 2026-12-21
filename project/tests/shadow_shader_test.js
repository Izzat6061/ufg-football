// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Rasterize the exact production contact-shadow shaders, including blending.
(()=>{
 const p=gl.createProgram();
 gl.attachShader(p,compile(gl.VERTEX_SHADER,source(SOURCES['shadows.vert'],false,false)));
 gl.attachShader(p,compile(gl.FRAGMENT_SHADER,source(SOURCES['shadows.frag'],false,false)));
 gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error('Shadow link');gl.useProgram(p);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const corners=[-1,-1,1,-1,1,1,-1,-1,1,1,-1,1],vertices=[];
 for(let i=0;i<6;i++)vertices.push(corners[i*2],corners[i*2+1],0,corners[i*2],corners[i*2+1]);
 const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(vertices),gl.STATIC_DRAW);
 for(const [name,n,offset]of [['position',3,0],['corner',2,12]]){const i=gl.getAttribLocation(p,name);gl.enableVertexAttribArray(i);gl.vertexAttribPointer(i,n,gl.FLOAT,false,20,offset);}
 const identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];
 for(const name of ['projectionMatrix','viewMatrix'])gl.uniformMatrix4fv(gl.getUniformLocation(p,name),false,identity);
 gl.canvas.width=64;gl.canvas.height=64;gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.viewport(0,0,64,64);gl.disable(gl.CULL_FACE);gl.disable(gl.DEPTH_TEST);gl.disable(gl.SCISSOR_TEST);
 gl.clearColor(1,1,1,1);gl.clear(gl.COLOR_BUFFER_BIT);gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);gl.drawArrays(gl.TRIANGLES,0,6);gl.disable(gl.BLEND);
 function pixel(x,y){const b=new Uint8Array(4);gl.readPixels(x,y,1,1,gl.RGBA,gl.UNSIGNED_BYTE,b);return b;}
 const foot=pixel(14,32),body=pixel(32,32),edge=pixel(1,1);
 if(foot[0]>=190||body[0]<=foot[0]||body[0]>=245||edge[0]<253)throw Error('Contact shadow lacks soft attached core/body/fade: '+foot+'/'+body+'/'+edge);
 for(const c of [foot,body,edge])if(Math.max(...c.slice(0,3))-Math.min(...c.slice(0,3))>1)throw Error('Shadow introduces a colour tint');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Contact-shadow GL error');
 results.push('PASS actual contact-shadow raster: foot RGB '+foot[0]+', soft body '+body[0]+', transparent edge '+edge[0]);
 gl.deleteBuffer(b);gl.deleteVertexArray(vao);gl.deleteProgram(p);
})();
