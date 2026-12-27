// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

// Windows convenience entry. Launches the native Aster desktop, never a browser.
const { spawn } = require('node:child_process');
const { existsSync, readFileSync } = require('node:fs');
const path = require('node:path');
const { once } = require('node:events');
const readline = require('node:readline/promises');
const root = path.resolve(__dirname, '..');
const portable = !process.env.ASTER_SIM_ROOT && !!process.env.ASTER_SIM_HOME;
const home = path.resolve(process.env.ASTER_SIM_ROOT || process.env.ASTER_SIM_HOME ||
  path.join(root, '../../aster-sim'));
const entry = path.join(home, portable ? 'aster-sim.exe' : 'src/desktop-cli.js');

function check() {
  const metadata = path.join(home, portable ? 'release.json' : 'src/sdk-compat.json');
  if (!existsSync(entry) || !existsSync(metadata))
    throw Error('请将 ASTER_SIM_ROOT 设为模拟器源码根目录，或将 ASTER_SIM_HOME 设为 aster-sim.exe 所在目录。');
  const release = JSON.parse(readFileSync(metadata, 'utf8'));
  if (release.abi !== '5.0.0') throw Error('请使用支持 ABI 5.0.0 的 Aster 模拟器。');
  for (const target of ['riscv', 'xtensa']) {
    for (const name of ['aster.goldminer.party.ast', 'resources/assets/game.gma',
      'resources/assets/audio/party_room.mp3', 'resources/assets/audio/party_shift.mp3']) {
      if (!existsSync(path.join(root, 'dist', target, name)))
        throw Error('缺少 ' + target + ' 文件 ' + name + '，请使用完整试玩包。');
    }
  }
  console.log('Aster ' + (release.version || '源码版') + '  ·  ABI ' + release.abi);
}

function player(profile, number = 0) {
  const cpu = profile === 'osptek-p4' ? 'riscv' : 'xtensa';
  const args = ['--profile', profile, '--app',
    path.join(root, 'dist', cpu, 'aster.goldminer.party.ast')];
  if (number) {
    args.push('--state', path.join(process.env.LOCALAPPDATA, 'Aster', 'GoldMinerParty', 'P' + number),
      '--title', '黄金矿工 · P' + number + (number === 1 ? ' 建房' : ' 加入'));
  }
  const proc = spawn(portable ? entry : process.execPath, portable ? args : [entry, ...args],
    { cwd: home, stdio: 'inherit' });
  return once(proc, 'exit').then(([code]) => {
    if (code) throw Error('模拟器退出码 ' + code);
  });
}

async function pair() {
  const { createService, startClock } = require('../server/index.cjs');
  const room = createService({ host: '127.0.0.1', port: 17881 });
  await once(room.wss, 'listening');
  const stopClock = startClock(room.step);
  console.log('房间服务已在本机启动。两端点「局域网联机」，地址用 127.0.0.1。');
  console.log('P1 创建房间，P2 输入四位房间号。P2 点准备，P1 点开始比赛。');
  console.log('关闭两个模拟器后，房间服务会自动停止。');
  try {
    const results = await Promise.allSettled([player('osptek-p4', 1), player('lckfb-s3', 2)]);
    const failed = results.find(r => r.status === 'rejected');
    if (failed) throw failed.reason;
  } finally {
    stopClock();
    await room.close();
  }
}

async function main() {
  let mode = process.argv[2];
  if (!mode) {
    console.log('\n  黄金矿工 · 多人版\n\n  1   鱼鹰 P4C5\n  2   双开模拟器联机\n  3   立创 S3\n  4   为真实设备启动局域网房间服务\n');
    const choices = readline.createInterface({ input: process.stdin, output: process.stdout });
    try { mode = (await choices.question('输入序号，回车默认打开 P4C5  ')).trim() || '1'; }
    finally { choices.close(); }
  }
  if (mode === '4' || mode === 'lan') {
    const child = spawn(process.execPath, [path.join(root, 'server/index.cjs')], { stdio: 'inherit' });
    const [code] = await once(child, 'exit');
    process.exitCode = code || 0;
    return;
  }
  check();
  switch (mode) {
    case '--check':
      require('../server/index.cjs');
      console.log('两个安装包、配套资源和房间服务已就绪。');
      break;
    case '1': case 'p4': await player('osptek-p4'); break;
    case '2': case 'pair': await pair(); break;
    case '3': case 's3': await player('lckfb-s3'); break;
    default: throw Error('请选择 1、2、3 或 4。');
  }
}

main().catch(error => {
  console.error(error.code === 'EADDRINUSE' ? '17881 端口已占用。已有服务时可分别打开两台模拟器。'
    : error.code === 'MODULE_NOT_FOUND' ? '缺少房间服务依赖，请运行 npm --prefix server ci。' : error.message);
  process.exitCode = 1;
});
