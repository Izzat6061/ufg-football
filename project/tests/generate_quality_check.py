from pathlib import Path
import json,re,subprocess
folder=Path(__file__).resolve().parents[1] / 'app/src/main/assets/media/shaders'
shaders={p.name:p.read_text() for p in folder.iterdir() if p.suffix in ('.vert','.frag')}
script=r'''
const sources = SOURCES;
const gl = document.createElement('canvas').getContext('webgl2');
const checks = [];
function require(ok, text) { checks.push({pass:!!ok,text}); if(!ok) throw Error(text); }
try {
require(gl, 'WebGL2 / GLES 3 shader validation context');
gl.getExtension('EXT_color_buffer_float');
function source(name, packed) {
  let s = sources[name].replace(/#version[^\n]*\n/, '');
  if(name.endsWith('.frag')) {
    for(let i=0;i<3;i++) s=s.replace('out vec4 stdout'+i+';', 'layout(location = '+i+') out vec4 stdout'+i+';');
    s=s.replace('out vec4 stdout;', 'layout(location = 0) out vec4 stdout;');
  }
  return '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DShadow;\n#define texture2D texture\n'+
      (packed?'#define UFG_PACKED_BUFFERS 1\n':'')+s;
}
for(const packed of [false,true]) for(const name of ['simple','ambient','lighting','postprocess','overlay','zphase']) {
  const program = gl.createProgram();
  for(const [suffix,type] of [['.vert',gl.VERTEX_SHADER],['.frag',gl.FRAGMENT_SHADER]]) {
    const shader = gl.createShader(type); gl.shaderSource(shader,source(name+suffix,packed)); gl.compileShader(shader);
    require(gl.getShaderParameter(shader,gl.COMPILE_STATUS), (packed?'RGBA8 ':'RGBA16F ')+name+suffix+': '+gl.getShaderInfoLog(shader));
    gl.attachShader(program,shader);
  }
  gl.linkProgram(program); require(gl.getProgramParameter(program,gl.LINK_STATUS),name+' link: '+gl.getProgramInfoLog(program));
  gl.deleteProgram(program);
}
for(const packed of [false,true]) {
  const fb=gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER,fb);
  const textures=[];
  for(let i=0;i<3;i++) {
    const tex=gl.createTexture(); textures.push(tex); gl.bindTexture(gl.TEXTURE_2D,tex);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
    gl.texImage2D(gl.TEXTURE_2D,0,packed?gl.RGBA8:gl.RGBA16F,32,32,0,gl.RGBA,packed?gl.UNSIGNED_BYTE:gl.HALF_FLOAT,null);
    gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.COLOR_ATTACHMENT0+i,gl.TEXTURE_2D,tex,0);
  }
  const depth=gl.createTexture(); textures.push(depth); gl.bindTexture(gl.TEXTURE_2D,depth);
  gl.texImage2D(gl.TEXTURE_2D,0,gl.DEPTH_COMPONENT24,32,32,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
  gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,depth,0);
  gl.drawBuffers([gl.COLOR_ATTACHMENT0,gl.COLOR_ATTACHMENT1,gl.COLOR_ATTACHMENT2]);
  require(gl.checkFramebufferStatus(gl.FRAMEBUFFER)===gl.FRAMEBUFFER_COMPLETE,(packed?'RGBA8':'RGBA16F')+' framebuffer and depth complete');
  gl.clearColor(0,0,0,0); gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
  require(gl.getError()===gl.NO_ERROR,'No GLES errors allocating and clearing targets');
  for(const tex of textures) gl.deleteTexture(tex); gl.deleteFramebuffer(fb);
}
} catch(e) { checks.push({pass:false,text:String(e)}); }
document.getElementById('result').textContent = JSON.stringify(checks);
'''.replace('SOURCES',json.dumps(shaders))
# Python raw escaping preserves the JavaScript shader strings and regex.
script=script.replace('/#version[^\n]*\n/',r'/#version[^\n]*\n/') if False else script
script=script.replace('} catch(e) { checks.push({pass:false,text:String(e)}); }', (Path(__file__).resolve().parent/'quality_render_probe.js').read_text(encoding='utf-8')+'\n} catch(e) { checks.push({pass:false,text:String(e)}); }')
(Path(__file__).resolve().parent/'quality-render-test.html').write_text('<!doctype html><pre id="result">pending</pre><script>'+script+'</script>')

