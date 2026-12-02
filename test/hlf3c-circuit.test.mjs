// HW-01 / PEQ-08 (audio-plugins#416): the "circuit" figures for the HLF-3C in the Passive EQ's reference file are what the
// circuit model computes, so they can always be reproduced from docs/hardware-reference/circuits/hlf3c.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { entries } from '../docs/hardware-reference/circuits/hlf3c/figures.mjs';
import { lowCut, highCut, cornerHz, attenuationAt, lowCutDb, highCutDb } from '../docs/hardware-reference/circuits/hlf3c/sim.mjs';

const file = new URL('../shared/reference-measurements/passive-eq.json', import.meta.url);
const stored = JSON.parse(fs.readFileSync(file, 'utf8')).measurements.filter(m => m.kind === 'circuit' && String(m.model).includes('/hlf3c/'));

test('every HLF-3C circuit figure in the reference file is what the model computes', () => {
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

test('each section passes its band at 0 dB, so the unit has no insertion loss, as the datasheet says', () => {
  for (const p of lowCut) assert.ok(Math.abs(lowCutDb(p, p.label * 30)) < 0.05, `low cut ${p.label} Hz`);
  for (const p of highCut) assert.ok(Math.abs(highCutDb(p, p.label / 30)) < 0.05, `high cut ${p.label} Hz`);
});

test('every position is -3 dB within 10 % of the frequency on the panel', () => {
  for (const p of lowCut) { const r = cornerHz('low', p) / p.label; assert.ok(r > 0.9 && r < 1.1, `low cut ${p.label} Hz: ${r.toFixed(3)}`); }
  for (const p of highCut) { const r = cornerHz('high', p) / p.label; assert.ok(r > 0.9 && r < 1.1, `high cut ${p.label} Hz: ${r.toFixed(3)}`); }
});

test('every position falls at about 18 dB per octave, a third-order alignment, not the 12 dB per octave of a second-order section', () => {
  for (const [kind, list] of [['low', lowCut], ['high', highCut]])
    for (const p of list) {
      const one = attenuationAt(kind, p, 2), two = attenuationAt(kind, p, 4);
      assert.ok(one > 17 && one < 20, `${kind} ${p.label} Hz: one octave ${one.toFixed(1)} dB`);
      assert.ok(two > 35 && two < 39, `${kind} ${p.label} Hz: two octaves ${two.toFixed(1)} dB`);
      assert.ok(two - one > 17 && two - one < 19.5, `${kind} ${p.label} Hz: the second octave adds ${(two - one).toFixed(1)} dB`);
    }
});

test('the high cut inductors and capacitors follow the constant-K 500 ohm relation the drawing names', () => {
  for (const p of highCut) {
    const r0 = Math.sqrt((2 * p.lMilli * 1e-3) / (p.cMicro * 1e-6));
    assert.ok(r0 > 470 && r0 < 530, `high cut ${p.label} Hz: ${r0.toFixed(0)} ohms`);
  }
});
