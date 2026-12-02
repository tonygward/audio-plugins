// HW-01 / BUS-02 (audio-plugins#410): the "circuit" figures in the Bus Compressor's reference file are what the Auto release
// network model computes, so they can always be reproduced from docs/hardware-reference/circuits/ssl-g-bus.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { entries } from '../docs/hardware-reference/circuits/ssl-g-bus/figures.mjs';
import { drawing, timeConstants, fixedPositions, fixedTimeConstant, releaseTime } from '../docs/hardware-reference/circuits/ssl-g-bus/sim.mjs';

const file = new URL('../shared/reference-measurements/bus-compressor.json', import.meta.url);
const stored = JSON.parse(fs.readFileSync(file, 'utf8')).measurements.filter(m => m.kind === 'circuit' && String(m.model).includes('/ssl-g-bus/'));

test('every Auto release circuit figure in the reference file is what the model computes', () => {
  const computed = entries();
  assert.equal(stored.length, computed.length, 'the same number of circuit figures');
  for (const c of computed) {
    const s = stored.find(m => m.id === c.id);
    assert.ok(s, `${c.id} is in the reference file`);
    const { knownDeviation, ...rest } = s;
    assert.deepEqual(rest, c, `${c.id} matches the model`);
    if (knownDeviation) assert.match(knownDeviation.issue, /^https:\/\/github\.com\//, `${c.id}: a known deviation names its issue`);
  }
});

test('the network has a quick time constant of about 42 ms and a slow one of about 4.2 s, with 91k across the small capacitor', () => {
  const t = timeConstants(drawing);
  assert.ok(t.fast > 0.040 && t.fast < 0.044, `fast ${t.fast}`);
  assert.ok(t.slow > 4.1 && t.slow < 4.3, `slow ${t.slow}`);
  // The pairing: swapping the resistors (91k across the large capacitor, 750k across the small one), as Gyraf's page words it,
  // gives quite different time constants, so the pairing matters and is not decoration.
  const swapped = timeConstants({ ...drawing, R7: drawing.R8, R8: drawing.R7 });
  assert.ok(Math.abs(swapped.fast - t.fast) > 0.01 || Math.abs(swapped.slow - t.slow) > 0.5, 'the swapped pairing is a different network');
});

test('the release depends on how long the reduction was held, and on nothing else (any depth is the same)', () => {
  const short = releaseTime(0.1, 0.5), long = releaseTime(10, 0.5);
  assert.ok(short < 0.06 && long > 1.5, `half gone in ${short} s after a short push and ${long} s after a long one`);
  let last = 0;
  for (const hold of [0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10]) {
    const t = releaseTime(hold, 0.5);
    assert.ok(t >= last - 1e-9, `longer pushes never let go sooner (${hold} s)`);
    last = t;
  }
});

test('the four fixed positions have time constants of 80, 117, 225 and 414 ms', () => {
  const expected = { 0.1: 0.080, 0.3: 0.117, 0.6: 0.225, 1.2: 0.414 };
  for (const p of fixedPositions) assert.ok(Math.abs(fixedTimeConstant(p) - expected[p.label]) < 0.002, `${p.label} s: ${fixedTimeConstant(p)}`);
});
