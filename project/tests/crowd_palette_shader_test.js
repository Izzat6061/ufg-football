// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// Execute the production crowd helper functions in real fragment shaders.
(() => {
 const code=SOURCES['mobile.frag'];
 const variant=code.match(/int supporterVariant\([^]*?\n\}/)[0];
 const cloth=code.match(/vec3 supporterCloth\([^]*?\n\}/)[0];
 const vertex='#version 300 es\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}';
 function program(body){const p=gl.createProgram();gl.attachShader(p,compile(gl.VERTEX_SHADER,vertex));gl.attachShader(p,compile(gl.FRAGMENT_SHADER,'#version 300 es\nprecision highp float;precision highp int;out vec4 stdout;'+body));gl.linkProgram(p);if(!gl.getProgramParameter(p,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(p));return p;}
 gl.canvas.width=1;gl.canvas.height=1;gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.viewport(0,0,1,1);gl.disable(gl.BLEND);gl.disable(gl.DEPTH_TEST);gl.disable(gl.CULL_FACE);
 const vao=gl.createVertexArray();gl.bindVertexArray(vao);
 const p=program('uniform int seat,row;'+variant+'void main(){stdout=vec4(float(supporterVariant(seat,row))*.5,0,0,1);}');gl.useProgram(p);
 const seat=gl.getUniformLocation(p,'seat'),row=gl.getUniformLocation(p,'row'),pixel=new Uint8Array(4);let checked=0;
 for(let r=-10;r<=10;r++){gl.uniform1i(row,r);let previous=-1,counts=[0,0,0];for(let s=-30;s<30;s++){gl.uniform1i(seat,s);gl.drawArrays(gl.TRIANGLES,0,3);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,pixel);const v=Math.round(pixel[0]/127.5);if(v===previous)throw Error('Adjacent identical donor '+s+'/'+r);previous=v;counts[v]++;checked++;}if(counts.some(n=>n!==20))throw Error('Crowd variants not balanced');}
 gl.deleteProgram(p);
 const c=program('uniform vec3 crowdhomeprimary,crowdhomesecondary,crowdawayprimary,crowdawaysecondary;uniform vec3 source;uniform float side,mask;'+cloth+'void main(){stdout=vec4(supporterCloth(source,mask,side,1u),1);}');gl.useProgram(c);
 for(const key of ['crowdhomeprimary','crowdhomesecondary'])gl.uniform3f(gl.getUniformLocation(c,key),.8,.03,.02);
 for(const key of ['crowdawayprimary','crowdawaysecondary'])gl.uniform3f(gl.getUniformLocation(c,key),.02,.05,.8);
 function tint(rgb,side,mask=1){gl.uniform3fv(gl.getUniformLocation(c,'source'),rgb);gl.uniform1f(gl.getUniformLocation(c,'side'),side);gl.uniform1f(gl.getUniformLocation(c,'mask'),mask);gl.drawArrays(gl.TRIANGLES,0,3);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,pixel);return [...pixel.slice(0,3)];}
 const home=tint([.18,.2,.22],-19),away=tint([.18,.2,.22],19),skin=[.6,.38,.25];
 if(home[0]<home[2]*3||away[2]<away[0]*3)throw Error('Home/away shirt palette not separated');
 for(const side of [-19,19]){const face=tint(skin,side);if(face.some((v,i)=>Math.abs(v-Math.round(skin[i]*255))>1))throw Error('Crowd skin was recoloured');}
 const noMask=tint([.18,.2,.22],-19,0);if(noMask.some((v,i)=>Math.abs(v-Math.round([.18,.2,.22][i]*255))>1))throw Error('Pixels outside clothing mask changed');
 if(gl.getError()!==gl.NO_ERROR)throw Error('Crowd palette GL error');
 results.push('PASS actual crowd shader: '+checked+' seats without adjacent identical donors; balanced variants; home/away shirts separated; skin and unmasked pixels retained');gl.deleteProgram(c);gl.deleteVertexArray(vao);
})();
