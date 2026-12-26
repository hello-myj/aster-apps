// SPDX-License-Identifier: GPL-3.0-or-later
// Drive packaged guests through both application schedulers. No mock imports.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const assert = require('node:assert/strict');
const { Worker } = require('node:worker_threads');

const [sim, sample, notes, keyboard] = process.argv.slice(2).map(s => path.resolve(s));
if (!keyboard) throw Error('Usage: node platform-worker.cjs sim-root send-note.ast notes.ast keyboard.ast');
const { DesktopCatalog } = require(path.join(sim, 'src/desktop-catalog'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const files = [sample, notes, keyboard];
const expected = ['aster.example.sendnote','aster.notes','aster.keyboard','aster.notes'];
const kv = path.join('aster.notes', 'kv', Buffer.from('text').toString('hex'));

async function run(desktop) {
  const state = fs.mkdtempSync(path.join(os.tmpdir(), 'aster-launch-'));
  let worker, guard;
  try {
    if (desktop) {
      const catalog = new DesktopCatalog(state);
      for (const file of files) catalog.commit(loadPackage(file), fs.readFileSync(file));
    }
    const script = desktop ? 'desktop-worker.js' : 'worker.js';
    worker = new Worker(path.join(sim,'src',script), { workerData:{
      state, files, appId:expected[0], width:480, height:480, deviceProfile:{board:'osptek-p4-st7102'}
    } });
    function tap(x,y) {
      for (const action of [1,3]) worker.postMessage({type:'touch',x,y,action,slot:0});
    }
    const sequence = [];
    let finished = false;
    await new Promise((resolve,reject) => {
      guard = setTimeout(() => reject(Error('Timeout after ' + sequence.join(' -> '))),10000);
      worker.on('error',reject);
      worker.on('exit',code => {
        if (code || !finished) reject(Error('Worker exited early: ' + code));
        else resolve();
      });
      worker.on('message',msg => {
        try {
          if (msg.error) throw Error(msg.error);
          if (msg.type === 'home' || msg.type === 'done') {
            assert.equal(msg.code || 0,0);
            finished = true;
            return;
          }
          if (msg.type !== 'ready') return;
          assert.equal(msg.manifest.id, expected[sequence.length]);
          sequence.push(msg.manifest.id);
          if (sequence.length === 2) {
            // IPC previews require a user confirmation before writing.
            assert(!fs.existsSync(path.join(state,kv)));
            tap(350,435);
            tap(350,435);
            tap(220,145);
          } else if (sequence.length === 3) {
            assert.equal(fs.readFileSync(path.join(state,kv),'utf8'),'Hello from Aster');
            // nihao in offline Pinyin, first candidate, submit.
            for (const [x,y] of [[122,433],[334,369],[357,241],[287,305],[52,305],
                                  [404,241],[60,177],[420,433]]) tap(x,y);
          } else if (sequence.length === 4) tap(420,42);
        } catch (err) { reject(err); }
      });
    });
    assert.deepEqual(sequence,expected);
    assert.equal(fs.readFileSync(path.join(state,kv),'utf8'),'你好');
    console.log('PASS',script,sequence.join(' -> '),'IPC consent, UTF-8 commit and clean return');
  } finally {
    clearTimeout(guard);
    if (worker) await worker.terminate();
    if (path.dirname(state) === path.resolve(os.tmpdir()) && path.basename(state).startsWith('aster-launch-'))
      fs.rmSync(state,{recursive:true,force:true});
  }
}
run(false).then(()=>run(true)).catch(e=>{console.error(e);process.exitCode=1;});
