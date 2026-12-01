// The figures the reference tests compare against, from the circuit model (see README.md).
import { drawing, fitted, flat, relDb, panelPots } from './sim.mjs';

// The panel's largest amounts (the published ranges), which the figures are taken at.
export const panelMax = { lowBoost: 13.5, lowCut: 17.5, highBoost: 18 };

const grid = (lo, hi, n = 2000) => Array.from({ length: n }, (_, i) => lo * Math.pow(hi / lo, i / (n - 1)));

// Low Boost and Low Cut both at their largest panel amounts at one switch position: the dip above the boost.
export function boostAndCut(v, loIndex) {
  const s = panelPots(v, { loIndex, lowBoost: panelMax.lowBoost, lowCut: panelMax.lowCut });
  let dipDb = 1e9, dipHz = 0;
  for (const f of grid(20, 5000)) { const d = relDb(v, s, f); if (d < dipDb) { dipDb = d; dipHz = f; } }
  return { dipHz, dipDb, at20Hz: relDb(v, s, 20) };
}

// High Boost at its largest panel amount at 8 kHz: its peak and its width at half the peak (octaves), at Bandwidth 0
// (sharp) and 10 (broad).
export function highBoost(v, bw) {
  const s = panelPots(v, { hbIndex: 3, highBoost: panelMax.highBoost, bw });
  let peakDb = -1e9, peakHz = 0;
  for (const f of grid(1000, 40000)) { const d = relDb(v, s, f); if (d > peakDb) { peakDb = d; peakHz = f; } }
  let lo = peakHz, hi = peakHz;
  while (lo > 20 && relDb(v, s, lo) > peakDb / 2) lo /= 1.002;
  while (hi < 200000 && relDb(v, s, hi) > peakDb / 2) hi *= 1.002;
  return { peakDb, peakHz, widthOctaves: Math.log2(hi / lo) };
}

export function all(v) {
  return {
    boostAndCut: [0, 1, 2, 3].map(i => ({ lowHz: v.lo[i].f, ...boostAndCut(v, i) })),
    highBoost: { sharp: highBoost(v, 0), broad: highBoost(v, 1) },
  };
}

if (process.argv[1] && process.argv[1].endsWith('figures.mjs')) {
  const r = (x, d = 2) => Number(x.toFixed(d));
  for (const v of [drawing, fitted]) {
    const a = all(v);
    console.log(`== ${v.name}`);
    for (const b of a.boostAndCut) console.log(`  ${b.lowHz} Hz boost+cut: dip ${r(b.dipDb)} dB at ${r(b.dipHz, 0)} Hz, ${r(b.at20Hz)} dB at 20 Hz`);
    for (const k of ['sharp', 'broad']) { const h = a.highBoost[k]; console.log(`  8 kHz ${k}: +${r(h.peakDb)} dB at ${r(h.peakHz, 0)} Hz, ${r(h.widthOctaves, 3)} octaves at half`); }
  }
}

// The "circuit" entries for shared/reference-measurements/passive-eq.json. Each range spans both readings of the circuit
// (the drawing's values and the SMC 2024 fitted values), widened by a margin, since neither reading is certain.
export function entries() {
  const d = all(drawing), f = all(fitted);
  const model = 'docs/hardware-reference/circuits/eqp1a/figures.mjs';
  const base = {
    unit: 'Pultec EQP-1A', kind: 'circuit', model,
    source: 'EQP-1A passive network simulated from the RecPro and Gyraf drawings (values) and Barrera et al., SMC 2024 (fitted values)',
    url: 'https://recproaudio.com/diy_pro_audio/pultec_eqp1a.htm',
  };
  const span = (a, b, margin) => ({ min: Number((Math.min(a, b) - margin).toFixed(2)), max: Number((Math.max(a, b) + margin).toFixed(2)) });
  const out = [];
  d.boostAndCut.forEach((b, i) => {
    const g = f.boostAndCut[i];
    out.push({ ...base, id: `boost-and-cut-dip-${b.lowHz}hz`, quantity: 'boost_and_cut_dip_hz', conditions: { index: i }, units: 'Hz',
      statement: `Low Boost 13.5 dB and Low Cut 17.5 dB at ${b.lowHz} Hz: the dip above the boost is at ${b.dipHz.toFixed(0)} Hz (drawing) or ${g.dipHz.toFixed(0)} Hz (fitted)`,
      ...span(b.dipHz, g.dipHz, 0.1 * Math.min(b.dipHz, g.dipHz)) });
    out.push({ ...base, id: `boost-and-cut-dip-depth-${b.lowHz}hz`, quantity: 'boost_and_cut_dip_db', conditions: { index: i }, units: 'dB',
      statement: `Low Boost 13.5 dB and Low Cut 17.5 dB at ${b.lowHz} Hz: the dip is ${b.dipDb.toFixed(1)} dB (drawing) or ${g.dipDb.toFixed(1)} dB (fitted)`,
      ...span(b.dipDb, g.dipDb, 0.5) });
  });
  for (const [k, bw] of [['sharp', 0], ['broad', 1]]) {
    const a = d.highBoost[k], b = f.highBoost[k];
    out.push({ ...base, id: `high-boost-peak-${k}`, quantity: 'high_boost_peak_db', conditions: { bandwidth: bw }, units: 'dB',
      statement: `High Boost 18 dB at 8 kHz, Bandwidth ${bw ? 10 : 0}: +${a.peakDb.toFixed(1)} dB (drawing) or +${b.peakDb.toFixed(1)} dB (fitted)`,
      ...span(a.peakDb, b.peakDb, 0.5) });
    out.push({ ...base, id: `high-boost-width-${k}`, quantity: 'high_boost_width_octaves', conditions: { bandwidth: bw }, units: 'octaves',
      statement: `High Boost 18 dB at 8 kHz, Bandwidth ${bw ? 10 : 0}: ${a.widthOctaves.toFixed(2)} octaves wide at half its boost (drawing) or ${b.widthOctaves.toFixed(2)} (fitted)`,
      ...span(a.widthOctaves, b.widthOctaves, 0.15) });
  }
  return out;
}
