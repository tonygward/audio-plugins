// The figures the reference tests compare against, from the Auto release network model (see README.md).
import { drawing, timeConstants, fixedPositions, fixedTimeConstant, releaseTime } from './sim.mjs';

export const holds = [0.1, 0.5, 2, 10];
export const fractions = [0.5, 0.1];

if (process.argv[1] && process.argv[1].endsWith('figures.mjs')) {
  const r = (x, d = 3) => Number(x.toFixed(d));
  const t = timeConstants();
  console.log(`the network's time constants: ${r(t.fast)} s and ${r(t.slow, 2)} s`);
  for (const p of fixedPositions) console.log(`the ${p.label} s position: ${r(fixedTimeConstant(p))} s time constant`);
  for (const h of holds) console.log(`after ${h} s held: half gone in ${r(releaseTime(h, 0.5))} s, nine tenths in ${r(releaseTime(h, 0.1))} s`);
}

// The "circuit" entries for shared/reference-measurements/bus-compressor.json: how long the gain reduction takes to fall to a
// fraction of what it was, after being held. The engine's reduction is measured after a hold at a steady level with a 1 ms
// attack and the input then taken away; the engine's peak detector lets go over about 10 ms, so the shortest hold reads a few
// milliseconds longer than the network alone, which the range allows for (the engine is within 6 % of the network everywhere).
export function entries() {
  const model = 'docs/hardware-reference/circuits/ssl-g-bus/figures.mjs';
  const base = {
    unit: 'SSL G series bus compressor', kind: 'circuit', model,
    source: 'Auto release network simulated from the SSL "Compressor Time Constants" drawing 82E27, as redrawn by Gyraf',
    url: 'https://gyraf.dk/gy_pd/ssl/ssl_82e27.gif',
  };
  const out = [];
  for (const fraction of fractions)
    for (const hold of holds) {
      const t = releaseTime(hold, fraction);
      const share = fraction === 0.5 ? 'half' : 'nine tenths';
      const margin = fraction === 0.5 ? Math.max(0.006, 0.06 * t) : 0.05 * t;
      out.push({
        ...base, id: `auto-release-${fraction === 0.5 ? 't50' : 't90'}-hold-${hold}s`, quantity: 'auto_release_seconds',
        conditions: { holdSeconds: hold, fractionGone: Number((1 - fraction).toFixed(2)) }, units: 's',
        statement: `After ${hold} s of reduction, Auto lets go ${share} of it in ${t.toFixed(3)} s (the two-stage network of drawing 82E27)`,
        min: Number((t - margin).toFixed(3)), max: Number((t + margin).toFixed(3)),
      });
    }
  return out;
}
