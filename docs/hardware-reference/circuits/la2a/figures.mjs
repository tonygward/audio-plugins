// The figures the reference tests compare against, from the circuit model (see README.md).
import { drawing, dropAtReduction, floorDb, emphasisDb, emphasisCorners } from './sim.mjs';

export const reductions = [10, 20, 30, 40];

export function all(v = drawing) {
  return {
    drop: reductions.map(g => ({ reductionDb: g, dropDb: dropAtReduction(v, g) })),
    floorDb: floorDb(v),
    emphasis: [100, 1000, 15000].map(hz => ({ hz, db: emphasisDb(v, hz) })),
    corners: emphasisCorners(v),
  };
}

if (process.argv[1] && process.argv[1].endsWith('figures.mjs')) {
  const r = (x, d = 2) => Number(x.toFixed(d));
  const a = all();
  for (const d of a.drop) console.log(`${d.reductionDb} dB of gain reduction: the side chain's drive falls ${r(-d.dropDb)} dB`);
  console.log(`floor (cell shorted): ${r(a.floorDb)} dB`);
  for (const e of a.emphasis) console.log(`R37 at 1 Mohm, ${e.hz} Hz: ${r(e.db)} dB`);
  console.log(`rises from ${r(a.corners.riseHz, 0)} Hz, levels off at ${r(a.corners.levelHz, 0)} Hz`);
}

// The "circuit" entries for shared/reference-measurements/optical-leveller.json. The range around each figure allows for
// the drawing's resistor values being read from a scan and for component tolerance (about 10 %).
export function entries() {
  const a = all();
  const model = 'docs/hardware-reference/circuits/la2a/figures.mjs';
  const base = {
    unit: 'Teletronix LA-2A', kind: 'circuit', model,
    source: 'LA-2A attenuator and side chain tap simulated from the Teletronix schematic S-1014-1J (3-18-66)',
    url: 'https://www.steampoweredradio.com/pdf/teletronix/Teletronix%20LA-2A%20Leveling%20Amplifier%20Circa%201966.pdf',
  };
  const around = (x, margin) => ({ min: Number((x - margin).toFixed(2)), max: Number((x + margin).toFixed(2)) });
  const out = a.drop.map(d => ({
    ...base, id: `side-chain-drop-${d.reductionDb}db`, quantity: 'side_chain_drop_db', conditions: { reductionDb: d.reductionDb }, units: 'dB',
    statement: `With the cell holding back ${d.reductionDb} dB of gain, the side chain's tap (between R6 and R7) falls ${(-d.dropDb).toFixed(1)} dB`,
    ...around(d.dropDb, 1.0),
  }));
  out.push({
    ...base, id: 'side-chain-drop-floor', quantity: 'side_chain_drop_db', conditions: { reductionDb: 80 }, units: 'dB',
    statement: `With the cell shorted the tap falls ${(-a.floorDb).toFixed(1)} dB and no further, because R7 and R6 form a divider on their own`,
    ...around(a.floorDb, 1.0),
  });
  // audio-plugins#421: the Limit response control at its largest (R37 at 1 MOhm), relative to flat, at three frequencies.
  for (const e of a.emphasis)
    out.push({
      ...base, id: `limit-response-${e.hz}hz`, quantity: 'limit_response_db', conditions: { hz: e.hz, amount: 1 }, units: 'dB',
      statement: `With the Limit response control (R37) at its largest, the side chain's drive at ${e.hz} Hz is ${e.db.toFixed(1)} dB relative to R37 at zero (flat)`,
      ...around(e.db, 0.5),
    });
  return out;
}
