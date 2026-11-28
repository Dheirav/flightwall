// Draws the program icon (a paper plane on dark blue) at several sizes and writes native/flightwall.ico.
const fs = require('fs'), path = require('path');
const sizes = [16, 24, 32, 48, 64];
function inPoly(x, y, p) { let c = false; for (let i = 0, j = p.length - 1; i < p.length; j = i++) { if (((p[i][1] > y) !== (p[j][1] > y)) && (x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0])) c = !c; } return c; }
const plane = [[0.80, 0.20], [0.20, 0.50], [0.43, 0.58], [0.52, 0.80]];
const fold = [[0.80, 0.20], [0.43, 0.58], [0.52, 0.80]];
function pixel(u, v) {   // colour at one point of the unit square, as [r,g,b,a] 0-255
  const r = 0.2, dx = Math.max(Math.abs(u - 0.5) - (0.5 - r), 0), dy = Math.max(Math.abs(v - 0.5) - (0.5 - r), 0);
  if (Math.hypot(dx, dy) > r) return [0, 0, 0, 0];
  if (inPoly(u, v, fold)) return [90, 170, 235, 255];
  if (inPoly(u, v, plane)) return [190, 228, 255, 255];
  for (const [cx, cy, cr] of [[0.2, 0.78, 0.045], [0.3, 0.68, 0.035], [0.38, 0.6, 0.025]]) if (Math.hypot(u - cx, v - cy) < cr) return [124, 196, 255, 255];
  return [11, 18, 32, 255];
}
const images = sizes.map(n => {
  const px = Buffer.alloc(n * n * 4), SS = 4;
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) { const c = pixel((x + (sx + 0.5) / SS) / n, (y + (sy + 0.5) / SS) / n); r += c[0] * c[3]; g += c[1] * c[3]; b += c[2] * c[3]; a += c[3]; }
    const o = ((n - 1 - y) * n + x) * 4, cnt = SS * SS;   // bottom-up rows, BGRA
    px[o] = a ? b / a : 0; px[o + 1] = a ? g / a : 0; px[o + 2] = a ? r / a : 0; px[o + 3] = a / cnt;
  }
  const hdr = Buffer.alloc(40); hdr.writeUInt32LE(40, 0); hdr.writeInt32LE(n, 4); hdr.writeInt32LE(n * 2, 8); hdr.writeUInt16LE(1, 12); hdr.writeUInt16LE(32, 14); hdr.writeUInt32LE(n * n * 4, 20);
  const mask = Buffer.alloc(((n + 31) >> 5) * 4 * n);
  return Buffer.concat([hdr, px, mask]);
});
const dir = Buffer.alloc(6 + 16 * sizes.length); dir.writeUInt16LE(0, 0); dir.writeUInt16LE(1, 2); dir.writeUInt16LE(sizes.length, 4);
let off = dir.length; sizes.forEach((n, i) => { const o = 6 + 16 * i; dir[o] = n; dir[o + 1] = n; dir.writeUInt16LE(1, o + 4); dir.writeUInt16LE(32, o + 6); dir.writeUInt32LE(images[i].length, o + 8); dir.writeUInt32LE(off, o + 12); off += images[i].length; });
fs.writeFileSync(path.join(__dirname, '..', 'native', 'flightwall.ico'), Buffer.concat([dir, ...images]));
console.log('icon written');
