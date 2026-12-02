// The figures the reference tests compare against, from the HLF-3C circuit model (see README.md).
import { lowCut, highCut, cornerHz, attenuationAt } from './sim.mjs';

const kHz = hz => (hz >= 1000 ? `${hz / 1000} kHz` : `${hz} Hz`);

if (process.argv[1] && process.argv[1].endsWith('figures.mjs')) {
  const r = (x, d = 1) => Number(x.toFixed(d));
  for (const [kind, list] of [['low', lowCut], ['high', highCut]])
    for (const p of list)
      console.log(`${kind} cut ${kHz(p.label)}: -3 dB at ${r(cornerHz(kind, p), 0)} Hz (${r(cornerHz(kind, p) / p.label, 2)} of the label), ${r(attenuationAt(kind, p, 2))} dB down one octave beyond it, ${r(attenuationAt(kind, p, 4))} dB two octaves beyond`);
}

// The "circuit" entries for shared/reference-measurements/passive-eq.json: how far down each position of each section is one
// octave beyond its own corner. Each is compared with the engine's response at one octave beyond the position's panel
// frequency, so it checks the shape (the order and alignment), not the corner. The range allows for the values being read from
// a hand-drawn scan and for the ladder's small departures from an ideal alignment.
export function entries() {
  const model = 'docs/hardware-reference/circuits/hlf3c/figures.mjs';
  const base = {
    unit: 'Pultec HLF-3C', kind: 'circuit', model,
    source: 'HLF-3C filter sections simulated from the Pulse Techniques hand-drawn schematic (constant-K 500 ohm)',
    url: 'http://www.gyraf.dk/schematics/Pultec_HLF3.pdf',
  };
  const out = [];
  for (const [kind, list, section, quantity] of [['low', lowCut, 'low cut-off', 'low_cut_attenuation_db'], ['high', highCut, 'high cut-off', 'high_cut_attenuation_db']])
    list.forEach((p, i) => {
      const db = attenuationAt(kind, p, 2);
      out.push({
        ...base, id: `hlf3c-${kind}-cut-${p.label}hz-octave`, quantity, conditions: { position: i + 1, octaves: 1 }, units: 'dB',
        statement: `The ${section} section at ${kHz(p.label)} is ${db.toFixed(1)} dB down one octave beyond its own corner (an 18 dB per octave, third-order shape)`,
        min: Number((db - 1.5).toFixed(2)), max: Number((db + 1.5).toFixed(2)),
      });
    });
  return out;
}
