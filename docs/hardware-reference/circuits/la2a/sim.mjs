// HW-01 / OPT-20 (audio-plugins#409): the Teletronix LA-2A's input attenuator and side chain tap, from the 1966
// schematic (drawing S-1014-1J, Teletronix Engineering Co., revised 3-18-66). See README.md for each value and where it
// is on the drawing. Nothing here is a measurement of a unit.
//
//   input transformer T1 secondary --R6 68k--> tap N --R7 2.7k--> M --> first valve grid
//   M to ground: the T4A cell in parallel with the Gain control R1 (100k)
//   side chain: tap N --[R37 in parallel with C12]--> Peak Reduction control R2 (100k to ground) --> control amplifier V3
//
// The transformer is taken as an ideal source: R5 (68k) across its secondary then changes nothing at the tap.

export const drawing = {
  name: 'drawing',
  R6: 68e3,    // series resistor after the input transformer
  R7: 2.7e3,   // between the tap and the cell and Gain control
  R1: 100e3,   // Gain control, across the cell
  R37: 1e6,    // "LIM. RESP. ADJ." (the rear control), largest value
  C12: 1e-9,   // .001 uF across R37
  R2: 100e3,   // Peak Reduction control
};

// Solves the attenuator's two nodes for a cell resistance (Infinity = dark) by Gaussian elimination, so it does not share
// the engine's closed form. Returns the voltages at the tap N and at M, for a 1 V input.
export function nodes(v, cellOhms) {
  const gc = Number.isFinite(cellOhms) ? 1 / cellOhms : 0;
  const g6 = 1 / v.R6, g7 = 1 / v.R7, g1 = 1 / v.R1;
  // (vin - N) g6 = (N - M) g7 ;  (N - M) g7 = M (g1 + gc)
  const a = [[g6 + g7, -g7, g6], [-g7, g7 + g1 + gc, 0]];
  const f = a[1][0] / a[0][0];
  const a11 = a[1][1] - f * a[0][1], b1 = a[1][2] - f * a[0][2];
  const M = b1 / a11;
  const N = (a[0][2] - a[0][1] * M) / a[0][0];
  return { N, M };
}

const db = x => 20 * Math.log10(x);

// The gain reduction (dB, positive) the cell causes, and how far the tap's level falls (dB, zero or negative).
export function reductionDb(v, cellOhms) { return -db(nodes(v, cellOhms).M / nodes(v, Infinity).M); }
export function tapDropDb(v, cellOhms) { return db(nodes(v, cellOhms).N / nodes(v, Infinity).N); }

// The tap's drop when the cell holds back 'reduction' dB, found by bisection on the cell's resistance.
export function dropAtReduction(v, reduction) {
  let lo = 1e-3, hi = 1e12;   // ohms; the reduction falls as the resistance rises
  for (let i = 0; i < 200; i++) {
    const mid = Math.sqrt(lo * hi);
    if (reductionDb(v, mid) > reduction) lo = mid; else hi = mid;
  }
  return tapDropDb(v, Math.sqrt(lo * hi));
}

// The tap's level with the cell shorted, the floor the drop can never go beyond.
export function floorDb(v) { return tapDropDb(v, 1e-9); }

// The side chain's frequency response between the tap and the Peak Reduction control's top: R37 in parallel with C12,
// then R2 to ground, relative to R37 at zero (flat). Returns dB.
export function emphasisDb(v, hz, r37 = v.R37) {
  const w = 2 * Math.PI * hz;
  // Z = R37 / (1 + jw R37 C12);  H = R2 / (R2 + Z)
  const re = 1, im = w * r37 * v.C12;               // 1 + jwRC
  const d = (re * re + im * im);
  const zRe = r37 * re / d, zIm = -r37 * im / d;    // R37 / (1 + jwRC)
  const nRe = v.R2, nIm = 0, dRe = v.R2 + zRe, dIm = zIm;
  return db(Math.hypot(nRe, nIm) / Math.hypot(dRe, dIm));
}

// The corner frequencies of that response: where the rise starts and where it levels off.
export function emphasisCorners(v, r37 = v.R37) {
  return { riseHz: 1 / (2 * Math.PI * r37 * v.C12), levelHz: 1 / (2 * Math.PI * v.C12 * (r37 * v.R2) / (r37 + v.R2)) };
}
