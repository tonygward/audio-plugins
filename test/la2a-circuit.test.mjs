// HW-01 / OPT-20 (audio-plugins#409): the "circuit" figures in the Optical Leveller's reference file are what the LA-2A
// circuit model computes, so they can always be reproduced from docs/hardware-reference/circuits/la2a.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { entries } from '../docs/hardware-reference/circuits/la2a/figures.mjs';
import { drawing, nodes, reductionDb, tapDropDb, dropAtReduction, floorDb, emphasisDb, emphasisCorners } from '../docs/hardware-reference/circuits/la2a/sim.mjs';

const file = new URL('../shared/reference-measurements/optical-leveller.json', import.meta.url);
const stored = JSON.parse(fs.readFileSync(file, 'utf8')).measurements.filter(m => m.kind === 'circuit');

test('every circuit figure in the reference file is what the model computes', () => {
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

test('with the cell dark there is no reduction and no drop, and the audio path has the divider the drawing shows', () => {
  assert.ok(Math.abs(reductionDb(drawing, Infinity)) < 1e-9);
  assert.ok(Math.abs(tapDropDb(drawing, Infinity)) < 1e-9);
  const { N, M } = nodes(drawing, Infinity);
  assert.ok(Math.abs(M - drawing.R1 / (drawing.R6 + drawing.R7 + drawing.R1)) < 1e-12, 'audio gain with the cell dark');
  assert.ok(Math.abs(N - (drawing.R7 + drawing.R1) / (drawing.R6 + drawing.R7 + drawing.R1)) < 1e-12, 'tap share with the cell dark');
});

test('a darker cell lowers the audio and the tap, and the tap stops at the floor R7 and R6 set', () => {
  let lastReduction = 0, lastDrop = 0;
  for (const cell of [1e6, 1e5, 3e4, 1e4, 3e3, 1e3, 300, 100]) {
    const g = reductionDb(drawing, cell), d = tapDropDb(drawing, cell);
    assert.ok(g > lastReduction && d < lastDrop, `${cell} ohms`);
    lastReduction = g; lastDrop = d;
  }
  const expectedFloor = 20 * Math.log10((drawing.R7 / (drawing.R6 + drawing.R7)) / ((drawing.R7 + drawing.R1) / (drawing.R6 + drawing.R7 + drawing.R1)));
  assert.ok(Math.abs(floorDb(drawing) - expectedFloor) < 1e-6);
  assert.ok(dropAtReduction(drawing, 60) > expectedFloor, 'never beyond the floor');
  // The drop is close to the reduction while it is light (the loop is strong) and flattens when it is deep.
  assert.ok(Math.abs(dropAtReduction(drawing, 3) / 3 + 1) < 0.2, 'about 1 dB of drop per dB of reduction at first');
  assert.ok(dropAtReduction(drawing, 40) - dropAtReduction(drawing, 30) > -3, 'little more drop deep down');
});

test('the Limit response control (R37) is flat at zero and, at its largest, lifts the highs relative to the lows', () => {
  for (const hz of [20, 100, 1000, 15000]) assert.ok(Math.abs(emphasisDb(drawing, hz, 0)) < 1e-9, `flat at ${hz} Hz with R37 at zero`);
  const low = emphasisDb(drawing, 100), mid = emphasisDb(drawing, 1000), high = emphasisDb(drawing, 15000);
  assert.ok(low < mid && mid < high, 'rises with frequency');
  assert.ok(high - low > 18 && high - low < 22, `about 20 dB between 100 Hz and 15 kHz (${(high - low).toFixed(1)})`);
  assert.ok(high > -0.5, 'full level at 15 kHz');
  const c = emphasisCorners(drawing);
  assert.ok(c.riseHz > 150 && c.riseHz < 170 && c.levelHz > 1700 && c.levelHz < 1800, `rises from ${c.riseHz.toFixed(0)} Hz, levels off at ${c.levelHz.toFixed(0)} Hz`);
  // The manual: the largest setting gives "approximately 10 dB more reduction at 15 KC than at frequencies below 1 KC".
  // With about 3 to 1 in Compress, the reduction follows the drive at about two thirds, so the drive difference between
  // 15 kHz and 1 kHz is a lower bound and the one to 100 Hz an upper bound for that statement.
  const upper = (high - low) * 2 / 3, lower = (high - mid) * 2 / 3;
  assert.ok(lower < 10 && upper > 10, `10 dB lies between ${lower.toFixed(1)} and ${upper.toFixed(1)} dB of reduction difference`);
});
