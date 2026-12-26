// SPDX-License-Identifier: GPL-3.0-or-later
// Original 96 px folded memo, encoded directly as an ASTI RGB565A8 tile.
'use strict';
const fs = require('node:fs'), path = require('node:path');
const side = 96, pixels = side * side, data = Buffer.alloc(16 + pixels * 3);
data.write('ASTI');
[1, side, side].forEach((v, i) => data.writeUInt16LE(v, 4 + 2 * i));
data[10] = 4;
data.writeUInt32LE(pixels * 3, 12);

function rounded(x, y, left, top, right, bottom, r) {
  const dx = Math.max(0, left + r - x, x - right + r);
  const dy = Math.max(0, top + r - y, y - bottom + r);
  return dx * dx + dy * dy <= r * r;
}

function sample(x, y) {
  if (!rounded(x, y, 0, 0, side, side, 23)) return null;
  const t = (x + 2 * y) / (side * 3);
  const base = [255 - 6 * t, 222 - 47 * t, 109 - 67 * t];
  if (x + y > 135 || !rounded(x, y, 18, 15, 78, 75, 8)) return base;
  if (x > 57 && y > 57) return [210, 121, 31];
  if (rounded(x, y, 28, 28, 68, 34, 3) || rounded(x, y, 28, 41, 68, 47, 3) ||
      rounded(x, y, 28, 54, 49, 60, 3)) return [24, 46, 52];
  return [255, 253, 246];
}

for (let p = 0; p < pixels; ++p) {
  const rgb = [0, 0, 0];
  let count = 0;
  for (let i = 0; i < 16; ++i) {
    const c = sample(p % side + (i % 4 + 0.5) / 4, Math.floor(p / side) + ((i >> 2) + 0.5) / 4);
    if (c) { ++count; c.forEach((v, j) => rgb[j] += v); }
  }
  if (count) {
    const [r, g, b] = rgb.map(v => Math.round(v / count));
    data.writeUInt16LE((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3), 16 + 2 * p);
    data[16 + pixels * 2 + p] = Math.round(255 * count / 16);
  }
}
fs.writeFileSync(path.join(__dirname, '../icon.bin'), data);
