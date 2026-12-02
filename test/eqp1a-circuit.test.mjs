// HW-01 / PEQ-07 (audio-plugins#408): the "circuit" figures in the Passive EQ's reference file are what the EQP-1A
// circuit model computes, so they can always be reproduced from docs/hardware-reference/circuits/eqp1a.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { entries } from '../docs/hardware-reference/circuits/eqp1a/figures.mjs';
import { drawing, fitted, flat, relDb, freqs } from '../docs/hardware-reference/circuits/eqp1a/sim.mjs';

const file = new URL('../shared/reference-measurements/passive-eq.json', import.meta.url);
const stored = JSON.parse(fs.readFileSync(file, 'utf8')).measurements.filter(m => m.kind === 'circuit' && String(m.model).includes('/eqp1a/'));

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

test('with every control at zero, the network is flat from 20 Hz to 20 kHz', () => {
  for (const v of [drawing, fitted])
    for (const f of freqs()) assert.ok(Math.abs(relDb(v, flat, f)) < 1e-3, `${v.name} at ${f.toFixed(0)} Hz`);
});

test('each control does what its name says', () => {
  for (const v of [drawing, fitted]) {
    assert.ok(relDb(v, { ...flat, lb: 1, loIndex: 2 }, 20) > 6, `${v.name}: low boost lifts the bass`);
    assert.ok(relDb(v, { ...flat, lc: 1, loIndex: 2 }, 20) < -6, `${v.name}: low cut lowers the bass`);
    assert.ok(relDb(v, { ...flat, hb: 1, hbIndex: 3 }, v.hb[3].f) > 6, `${v.name}: high boost lifts its frequency`);
    assert.ok(relDb(v, { ...flat, hc: 1, hcIndex: 1 }, 20000) < -6, `${v.name}: high cut lowers the treble`);
  }
});
