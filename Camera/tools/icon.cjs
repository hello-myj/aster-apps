// SPDX-License-Identifier: GPL-3.0-or-later
// Rebuild the launcher tile with the simulator's local canvas and RGB565 encoder.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { createCanvas, to565 } = require(path.resolve(process.argv[2], 'src/graphics'));
const n = 64, image = createCanvas(n, n), ctx = image.getContext('2d');
function box(x, y, w, h, r, color) {
  ctx.fillStyle = color;
  ctx.beginPath();
  ctx.roundRect(x, y, w, h, r);
  ctx.fill();
}
function dot(x, y, r, color) {
  ctx.fillStyle = color;
  ctx.beginPath();
  ctx.arc(x, y, r, 0, Math.PI * 2);
  ctx.fill();
}
const bg = ctx.createLinearGradient(4, 0, 58, 64);
bg.addColorStop(0, '#34455e');
bg.addColorStop(1, '#0a111d');
box(0, 0, 64, 64, 15, bg);
box(22, 12, 20, 13, 4, '#67e4c1');
box(8, 18, 48, 33, 7, '#67e4c1');
dot(32, 34, 14, '#102437');
dot(32, 34, 10, '#36899f');
dot(32, 34, 7, '#102437');
dot(29, 30, 3, '#e9fff5');
dot(49, 24, 2, '#102437');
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
