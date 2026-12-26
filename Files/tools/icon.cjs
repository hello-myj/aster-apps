// SPDX-License-Identifier: GPL-3.0-or-later
// Render the two-tone folder as a 64px ASTI launcher tile.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { createCanvas, to565 } = require(path.resolve(process.argv[2], 'src/graphics'));
const n = 64;
const image = createCanvas(n, n), ctx = image.getContext('2d');
function box(color, x, y, w, h, radius) {
  ctx.fillStyle = color;
  ctx.beginPath();
  ctx.roundRect(x, y, w, h, radius);
  ctx.fill();
}
const bg = ctx.createLinearGradient(4, 0, 50, 62);
bg.addColorStop(0, '#3785ff');
bg.addColorStop(1, '#1545be');
box(bg, 0, 0, n, n, 15);
box('#e9951c', 10, 15, 20, 18, 4);
box('#ee9c21', 10, 20, 44, 30, 5);
box('#b6d5ff', 14, 23, 34, 14, 3);
box('#ffffff', 16, 26, 34, 14, 3);
const front = ctx.createLinearGradient(0, 29, 0, 50);
front.addColorStop(0, '#ffe492');
front.addColorStop(1, '#ffb326');
box(front, 10, 30, 44, 21, 5);
box('#fff6d9', 36, 36, 12, 3, 1.5);
const bytes = Buffer.alloc(16 + n * n * 3);
bytes.write('ASTI');
bytes.writeUInt16LE(1, 4);
bytes.writeUInt16LE(n, 6);
bytes.writeUInt16LE(n, 8);
bytes[10] = 4;
bytes.writeUInt32LE(n * n * 3, 12);
to565(image).copy(bytes, 16);
const rgba = ctx.getImageData(0, 0, n, n).data;
for (let i = 0; i < n * n; i++) bytes[16 + 2 * n * n + i] = rgba[i * 4 + 3];
fs.writeFileSync(path.join(__dirname, '../icon.bin'), bytes);
