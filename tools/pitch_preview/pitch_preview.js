// Offline preview of the production Android pitch shader (simple.vert + mobile.frag)
// in headless Chromium/WebGL2, with the real generated pitch texture and the in-game
// broadcast camera. Used to judge turf changes without a phone.
//
//   node tools/pitch_preview/pitch_preview.js <pitch_full.png> <out.png> [shaderA.frag] [shaderB.frag]
//
// pitch_full.png: the four chunks dumped by UFG_DUMP_PITCH=<dir> (proceduralpitch.cpp),
// assembled 2x2 (01 02 / 03 04). With two shaders the output shows A (top) vs B (bottom).
const fs = require('fs'), path = require('path');
const { chromium } = require('playwright');
const root = path.resolve(__dirname, '../..');
const shaders = path.join(root, 'project/app/src/main/assets/media/shaders');
const [pitchPng, outPng, fragA = path.join(shaders, 'mobile.frag'), fragB] = process.argv.slice(2);
const dataUrl = f => 'data:image/png;base64,' + fs.readFileSync(f).toString('base64');
const input = {
  vert: fs.readFileSync(path.join(shaders, 'simple.vert'), 'utf8'),
  frags: [fragA, fragB].filter(Boolean).map(f => fs.readFileSync(f, 'utf8')),
  pitch: dataUrl(pitchPng),
  detail: dataUrl(path.join(root, 'project/app/src/main/assets/media/textures/pitch/seamlessgrass08.png')),
  // Broadcast camera after the 2026.21 retune: centre spot, near-side wing, box.
  evening: process.env.EVENING === '1' ? 1 : 0,
  views: [
    { eye: [0, -40.2, 14.5], focus: [0, 0, 0.6], fov: 24 },
    { eye: [30, -53.8, 14.5], focus: [30, -21, 0.6], fov: 27 },
    { eye: [38, -40, 14.5], focus: [45, 8, 0.6], fov: 24 },
  ],
};

const page = async () => {
  const browser = await chromium.launch();
  const p = await browser.newPage({ viewport: { width: 1920, height: 1200 } });
  const png = await p.evaluate(async (input) => {
    const W = 640, H = 288, cols = input.views.length, rows = input.frags.length;
    const canvas = document.createElement('canvas');
    canvas.width = W * cols; canvas.height = H * rows;
    const gl = canvas.getContext('webgl2', { preserveDrawingBuffer: true, antialias: true });
    if (!gl) throw Error('WebGL2 unavailable');
    const aniso = gl.getExtension('EXT_texture_filter_anisotropic');
    const load = src => new Promise(r => { const i = new Image(); i.onload = () => r(i); i.src = src; });
    const compile = (type, s) => {
      const sh = gl.createShader(type);
      gl.shaderSource(sh, '#version 300 es\nprecision highp float;precision highp int;\n#define UFG_LINEAR_OUTPUT 1\n#define texture2D texture\n' + s.replace(/#version[^\n]*\n/, ''));
      gl.compileShader(sh);
      if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(sh));
      return sh;
    };
    const texture = (img, srgb, unit) => {
      const t = gl.createTexture(); gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, srgb ? gl.SRGB8_ALPHA8 : gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, img);
      gl.generateMipmap(gl.TEXTURE_2D);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);
      if (aniso) gl.texParameterf(gl.TEXTURE_2D, aniso.TEXTURE_MAX_ANISOTROPY_EXT, 8);
      return t;
    };
    const pitchImg = await load(input.pitch), detailImg = await load(input.detail);
    // Reciprocal linear luminance of the detail photo, as the renderer computes it.
    const c2 = document.createElement('canvas'); c2.width = detailImg.width; c2.height = detailImg.height;
    const x2 = c2.getContext('2d'); x2.drawImage(detailImg, 0, 0);
    const px = x2.getImageData(0, 0, c2.width, c2.height).data; let sum = 0;
    const lin = c => { c /= 255; return c <= .04045 ? c / 12.92 : Math.pow((c + .055) / 1.055, 2.4); };
    for (let i = 0; i < px.length; i += 4) sum += .2126 * lin(px[i]) + .7152 * lin(px[i + 1]) + .0722 * lin(px[i + 2]);
    const recipLum = 1 / (sum / (px.length / 4));
    texture(pitchImg, true, 0);
    const flat = new Uint8Array(4 * 4 * 4).fill(255); for (let i = 0; i < 16; i++) { flat[i * 4] = 128; flat[i * 4 + 1] = 128; }
    const nt = gl.createTexture(); gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, nt);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, 4, 4, 0, gl.RGBA, gl.UNSIGNED_BYTE, flat); gl.generateMipmap(gl.TEXTURE_2D);
    texture(detailImg, true, 2);
    // Pitch plane: 120 x 80 m including the rim, tessellated for varyings.
    const N = 120, M = 80, pos = [], uv = [], idx = [];
    for (let j = 0; j <= M; j++) for (let i = 0; i <= N; i++) {
      const x = -60 + 120 * i / N, y = -40 + 80 * j / M; pos.push(x, y, 0); uv.push(i / N, j / M, 0);
    }
    for (let j = 0; j < M; j++) for (let i = 0; i < N; i++) {
      const a = j * (N + 1) + i; idx.push(a, a + 1, a + N + 1, a + 1, a + N + 2, a + N + 1);
    }
    const sub = (a, b) => a.map((v, i) => v - b[i]), dot = (a, b) => a.reduce((n, v, i) => n + v * b[i], 0);
    const matrices = (eye, focus, fov, aspect) => {
      const d = sub(focus, eye), yaw = Math.atan2(-d[0], d[1]), pitch = Math.atan2(-d[2], Math.hypot(d[0], d[1]));
      const c = Math.cos(yaw), s = Math.sin(yaw), cp = Math.cos(pitch), sp = Math.sin(pitch);
      const right = [c, s, 0], up = [-s * sp, c * sp, cp], back = [s * cp, -c * cp, sp];
      const k = 1 / Math.tan(fov * Math.PI / 360), n = .5, f = 260;
      return {
        view: [right[0], up[0], back[0], 0, right[1], up[1], back[1], 0, right[2], up[2], back[2], 0, -dot(right, eye), -dot(up, eye), -dot(back, eye), 1],
        proj: [k / aspect, 0, 0, 0, 0, k, 0, 0, 0, 0, -(f + n) / (f - n), -1, 0, 0, -2 * f * n / (f - n), 0],
      };
    };
    gl.enable(gl.DEPTH_TEST);
    for (let r = 0; r < rows; r++) {
      const prog = gl.createProgram();
      gl.attachShader(prog, compile(gl.VERTEX_SHADER, input.vert));
      gl.attachShader(prog, compile(gl.FRAGMENT_SHADER, input.frags[r]));
      gl.linkProgram(prog); if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(prog));
      gl.useProgram(prog);
      const vao = gl.createVertexArray(); gl.bindVertexArray(vao);
      const attr = (name, data, size) => {
        const at = gl.getAttribLocation(prog, name); if (at < 0) return;
        const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.STATIC_DRAW);
        gl.enableVertexAttribArray(at); gl.vertexAttribPointer(at, size, gl.FLOAT, false, 0, 0);
      };
      attr('position', pos, 3); attr('texcoord', uv, 3);
      for (const [name, v] of [['normal', [0, 0, 1]], ['tangent', [1, 0, 0]], ['bitangent', [0, 1, 0]]]) {
        const at = gl.getAttribLocation(prog, name); if (at >= 0) { gl.disableVertexAttribArray(at); gl.vertexAttrib3f(at, ...v); }
      }
      const ib = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint32Array(idx), gl.STATIC_DRAW);
      const U = n => gl.getUniformLocation(prog, n);
      gl.uniform1i(U('map_albedo'), 0); gl.uniform1i(U('map_normal'), 1); gl.uniform1i(U('map_pitchdetail'), 2);
      gl.uniform3f(U('materialbools'), 1, 0, 0); gl.uniform3f(U('materialparams'), 0, 0, 0);
      gl.uniform2f(U('crowdparams'), 0, 0); gl.uniform1f(U('pitchsurface'), 1); gl.uniform1f(U('playerskin'), 0);
      gl.uniform2f(U('pitchdetailparams'), recipLum, 80); gl.uniform1f(U('evening'), input.evening); gl.uniform1f(U('pitchdetailanisotropy'), 8);
      gl.uniformMatrix4fv(U('modelMatrix'), false, [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]);
      input.views.forEach((v, c) => {
        const m = matrices(v.eye, v.focus, v.fov, W / H);
        gl.uniformMatrix4fv(U('viewMatrix'), false, m.view); gl.uniformMatrix4fv(U('projectionMatrix'), false, m.proj);
        gl.viewport(c * W, (rows - 1 - r) * H, W, H); gl.scissor(c * W, (rows - 1 - r) * H, W, H); gl.enable(gl.SCISSOR_TEST);
        if (input.evening) gl.clearColor(.08, .10, .18, 1); else gl.clearColor(.32, .36, .40, 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
        gl.drawElements(gl.TRIANGLES, idx.length, gl.UNSIGNED_INT, 0);
      });
      const err = gl.getError(); if (err) throw Error('GL error ' + err);
    }
    return canvas.toDataURL('image/png');
  }, input);
  fs.writeFileSync(outPng, Buffer.from(png.split(',')[1], 'base64'));
  await browser.close();
};
page().catch(e => { console.error(e); process.exit(1); });
