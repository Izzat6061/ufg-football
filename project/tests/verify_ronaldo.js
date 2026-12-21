// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
// 2027.21: rewritten for the cr7 GLB that replaced the ronaldo_v14 body (tools/models/prepare_cr7.py).
// Usage: node project/tests/verify_ronaldo.js
'use strict';
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const project = path.resolve(__dirname, '..'), assets = path.join(project, 'app/src/main/assets');
const dir = path.join(assets, 'media/objects/players/donor');
const check = (ok, msg) => { if (!ok) throw Error(msg); };

const manifest = JSON.parse(fs.readFileSync(path.join(dir, 'manifest.json')));
const record = manifest.records.find(r => r.name === 'ronaldo');
check(record, 'ronaldo record');
check(record.retarget && record.retarget.preserveSourceBodyShape === true,
      'own body shape kept (arms outside the torso, like the other real-player models)');
check(record.triangles === 31597, 'source mesh kept whole (no decimation)');
check(manifest.records.length >= 20 && manifest.records.some(r => r.name === 'neymar' &&
      r.retarget && r.retarget.preserveSourceBodyShape), 'Neymar re-imported the same way');

// Kit texture: neutral fabric, no club print (crest, sponsor, stripes): low saturation, light.
const kitPath = path.join(dir, 'donor_ronaldo_kit_0.png');
function png(file) {  // minimal 8-bit RGB/RGBA PNG decoder (non-interlaced)
  const b = fs.readFileSync(file); let o = 8, w, h, type, idat = [];
  while (o < b.length) { const n = b.readUInt32BE(o), t = b.toString('ascii', o + 4, o + 8), d = b.subarray(o + 8, o + 8 + n);
    if (t === 'IHDR') { w = d.readUInt32BE(0); h = d.readUInt32BE(4); type = d[9]; check(d[8] === 8 && d[12] === 0, 'png format'); }
    if (t === 'IDAT') idat.push(d); o += 12 + n; }
  const ch = type === 6 ? 4 : type === 2 ? 3 : type === 0 ? 1 : 0; check(ch, 'png colour type');
  const raw = zlib.inflateSync(Buffer.concat(idat)), out = Buffer.alloc(w * h * ch), s = w * ch;
  for (let y = 0; y < h; y++) { const f = raw[y * (s + 1)], line = raw.subarray(y * (s + 1) + 1, (y + 1) * (s + 1));
    for (let x = 0; x < s; x++) { const a = x >= ch ? out[y * s + x - ch] : 0, up = y ? out[(y - 1) * s + x] : 0, c = x >= ch && y ? out[(y - 1) * s + x - ch] : 0;
      const p = a + up - c, pa = Math.abs(p - a), pb = Math.abs(p - up), pc = Math.abs(p - c);
      out[y * s + x] = (line[x] + [0, a, up, (a + up) >> 1, pa <= pb && pa <= pc ? a : pb <= pc ? up : c][f]) & 255; } }
  return { w, h, ch, data: out };
}
const kit = png(kitPath);
let dark = 0, coloured = 0, n = 0;
for (let i = 0; i < kit.w * kit.h; i += 7) {
  const r = kit.data[i * kit.ch], g = kit.data[i * kit.ch + (kit.ch > 1 ? 1 : 0)], b = kit.data[i * kit.ch + (kit.ch > 2 ? 2 : 0)];
  n++; if ((r + g + b) / 3 < 150) dark++; if (Math.max(r, g, b) - Math.min(r, g, b) > 25) coloured++;
}
check(dark / n < .01 && coloured / n < .01, `kit texture is neutral fabric (dark ${dark / n}, coloured ${coloured / n})`);
check(fs.existsSync(path.join(dir, 'donor_ronaldo_kit_0.kitmap')), 'kit map: the club design is laid on the shirt');
check(!fs.readdirSync(dir).some(f => /^donor_ronaldo_clubkit_/.test(f)), 'old ronaldo_v14 files removed');

// Geometry: arms hang outside the shirt (the first import left them inside the torso).
const native = fs.readFileSync(path.join(dir, 'ronaldo.ufgp'));
check(native.toString('ascii', 0, 7) === 'UFGDNR2', 'native format');
let o = 8; const u = () => { const v = native.readUInt32LE(o); o += 4; return v; };
const parts = u(), weights = u(); o += weights * 24;
const extent = {};
for (let p = 0; p < parts; p++) {
  const len = u(), tex = native.toString('utf8', o, o + len); o += len; u(); const nv = u(), ni = u();
  let maxX = 0; for (let v = 0; v < nv; v++) { const x = native.readFloatLE(o + v * 32), z = native.readFloatLE(o + v * 32 + 8);
    if (z > 1.0 && z < 1.25) maxX = Math.max(maxX, Math.abs(x)); }
  extent[path.basename(tex)] = maxX; o += nv * 32 + ni * 4;
}
check(o + 156 === native.length, 'model pivots tail');
check(extent['donor_ronaldo_skin_1.jpg'] > .2, 'arms/hands reach outside the torso at hip height');
check(Object.keys(extent).includes('ufg_numbers.png'), 'shirt number layer');

// Transfer-market stage banks for this model.
for (const e of ['ufgr', 'ufgt']) check(fs.existsSync(path.join(assets, 'media/reveal/ronaldo.' + e)), 'stage bank ' + e);
const credits = fs.readFileSync(path.join(assets, 'licenses/THIRD_PARTY_ASSETS.md'), 'utf8');
check(credits.includes('278ccae8f1ac42ce8f97b7cc88e45249') && credits.includes('CC BY 4.0'), 'CC BY attribution');
console.log('PASS verify_ronaldo: cr7 model, own body shape, neutral kit + kit map, arms outside, numbers, stage banks, attribution');
