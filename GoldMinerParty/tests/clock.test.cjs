// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const assert = require('node:assert/strict');
const test = require('node:test');
const { startClock } = require('../server/index.cjs');
const { TICK_MS } = require('../server/game.cjs');

// Advance monotonic time and fire the pending timer separately to emulate
// early callbacks, coarse Windows timer resolution, stalls and suspend.
function virtualClock(work = () => {}) {
  let time = 0, pending = null;
  const batches = [];
  const stop = startClock(ticks => {
    batches.push(ticks);
    work();
  }, {
    now: () => time,
    schedule(wake, delay) {
      assert.equal(pending, null, 'only one timer may be armed');
      assert.ok(delay >= 1 && delay <= TICK_MS);
      pending = { wake, delay };
      return pending;
    },
    cancel(handle) {
      if (handle === pending) pending = null;
    }
  });
  return {
    batches, stop,
    get pending() { return pending; },
    elapse(ms) { time += ms; },
    fireAt(ms) {
      assert.ok(ms >= time);
      time = ms;
      const { wake } = pending;
      pending = null;
      wake();
    }
  };
}

test('coarse timer wakeups do not accumulate drift over 25,000 deadlines', () => {
  const clock = virtualClock();
  assert.equal(TICK_MS, 40);
  const quantum = 15.625;
  let time = 0, ticks = 0;
  for (let i = 0; i < 25_000; ++i) {
    time += Math.ceil(clock.pending.delay / quantum) * quantum;
    clock.fireAt(time);
    ticks += clock.batches.at(-1);
    assert.equal(ticks, Math.floor(time / TICK_MS));
    if (ticks === 20) assert.ok(time >= 800 && time < 817);
  }
  assert.equal(ticks, 25_000);
  clock.stop();
});

test('early wakes never step and normal stalls advance in a single batch', () => {
  const clock = virtualClock();
  clock.fireAt(39.75);
  assert.equal(clock.pending.delay, 1);
  assert.deepEqual(clock.batches, []);
  clock.fireAt(46.6);
  assert.equal(clock.pending.delay, 34);
  clock.fireAt(200);
  clock.fireAt(291);
  assert.deepEqual(clock.batches, [1, 4, 2]);
  assert.equal(clock.pending.delay, 29);
  clock.stop();
});

test('the delay accounts for time spent stepping and never busy-loops', () => {
  const clock = virtualClock(() => clock.elapse(43));
  clock.fireAt(40);
  assert.equal(clock.pending.delay, 1);
  clock.fireAt(84);
  assert.deepEqual(clock.batches, [1, 1]);
  clock.stop();
});

test('suspend drops excess debt and resumes at the next original deadline', () => {
  const clock = virtualClock();
  const hour = 3_600_000;
  clock.fireAt(hour + 13);
  assert.deepEqual(clock.batches, [5]);
  assert.equal(clock.pending.delay, 27);
  clock.fireAt(hour + 40);
  assert.deepEqual(clock.batches, [5, 1]);
  assert.equal(clock.pending.delay, 40);
  clock.stop();
});

test('stop cancels queued callbacks, is idempotent and works inside step', () => {
  const first = virtualClock();
  const queued = first.pending.wake;
  first.stop();
  first.stop();
  assert.equal(first.pending, null);
  queued();
  assert.deepEqual(first.batches, []);
  assert.equal(first.pending, null);

  const second = virtualClock(() => second.stop());
  second.fireAt(40);
  assert.deepEqual(second.batches, [1]);
  assert.equal(second.pending, null);
});
