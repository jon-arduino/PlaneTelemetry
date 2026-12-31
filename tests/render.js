// node render.js <ESP32WebDisplay folder> <stream.bin> <output folder>
// Draws the recorded stream with ESP32WebDisplay's own renderer and saves a PNG for each shot.
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const [web, stream, out] = process.argv.slice(2);
const { Renderer, FrameParser } = require(path.join(path.resolve(web), 'test', 'lib.js')).core;
const crcT = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
const crc = b => { let c = ~0; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
const chunk = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), o = Buffer.alloc(b.length + 8); o.writeUInt32BE(d.length); b.copy(o, 4); o.writeUInt32BE(crc(b), b.length + 4); return o; };
function png(shots, S) {                     // side by side, enlarged S times
  const G = 10, w = shots[0].w, h = shots[0].h, W = (w * S + G) * shots.length - G, H = h * S;
  const raw = Buffer.alloc((W * 3 + 1) * H, 0xD0);
  for (let y = 0; y < H; y++) { raw[y * (W * 3 + 1)] = 0;
    shots.forEach((s, i) => { for (let x = 0; x < w * S; x++) { const v = s.rgba[((y / S) | 0) * w + ((x / S) | 0)]; const o = y * (W * 3 + 1) + 1 + (i * (w * S + G) + x) * 3; raw[o] = v & 255; raw[o + 1] = (v >> 8) & 255; raw[o + 2] = (v >> 16) & 255; } }); }
  const ih = Buffer.alloc(13); ih.writeUInt32BE(W); ih.writeUInt32BE(H, 4); ih[8] = 8; ih[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}
const data = fs.readFileSync(stream), r = new Renderer(), parser = new FrameParser((c, p) => r.exec(c, p));
let at = 0; const shots = [];
for (const line of fs.readFileSync(stream + '.index', 'utf8').trim().split('\n')) {
  const [end, name] = line.split(' '); parser.feed(new Uint8Array(data.subarray(at, +end))); at = +end;
  const { w, h } = r.snapSize(), rgba = new Uint32Array(w * h); r.presentSnapshot(rgba); shots.push({ name, w, h, rgba });
}
fs.mkdirSync(out, { recursive: true });
for (const s of shots) fs.writeFileSync(path.join(out, s.name + '.png'), png([s], 2));
fs.writeFileSync(path.join(out, 'all-1.png'), png(shots.slice(0, 5), 2)); fs.writeFileSync(path.join(out, 'all-2.png'), png(shots.slice(5), 2));
console.log(`${shots.length} shots, ${r.stats.bad} bad commands`);
