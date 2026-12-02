// HW-01 / PEQ-08 (audio-plugins#416): the Pulse Techniques Pultec HLF-3C program filter, from the manufacturer's own hand-drawn
// schematic (see README.md for every value and where it is on the drawing). Nothing here is a measurement of a unit.
//
//   source 500 ohm -> C-1 -> [L-1 to ground] -> C-2 -> L-2 -> [C-3 to ground] -> L-3 -> load 500 ohm
//   low cut-off section : C-1, C-2 in series with L-1 across the line between them (a high-pass tee)
//   high cut-off section: L-2, L-3 in series with C-3 across the line between them (a low-pass tee)
//
// "Constant K 500 ohm" (the drawing's own words). Each section is solved as an ABCD (transmission) matrix between the source and
// the load, so it shares nothing with the engine.

export const sourceOhms = 500, loadOhms = 500;

// Low cut-off positions (Hz): the switched series capacitance (C-1 = C-2, microfarads, the table on the drawing) and the shunt
// inductance L-1 (millihenries, the tapped toroid on the drawing).
export const lowCut = [
  { label: 50,   cMicro: 5.13, lMilli: 800 },
  { label: 80,   cMicro: 4.13, lMilli: 500 },
  { label: 100,  cMicro: 3.13, lMilli: 390 },
  { label: 150,  cMicro: 2.13, lMilli: 260 },
  { label: 250,  cMicro: 1.13, lMilli: 160 },
  { label: 500,  cMicro: 0.63, lMilli: 80 },
  { label: 750,  cMicro: 0.38, lMilli: 52 },
  { label: 1000, cMicro: 0.26, lMilli: 39 },
  { label: 1500, cMicro: 0.19, lMilli: 26 },
  { label: 2000, cMicro: 0.13, lMilli: 20 },
];

// High cut-off positions (Hz): the shunt capacitor C-3 (microfarads) and L-2 = L-3 (millihenries). The table gives C-3 for the
// positions on the panel; the inductances are on the drawing of an earlier version of the unit (1 to 12 kHz). The 15 kHz position
// exists only in the newer table, so its inductance is the constant-K relation L = R0^2 C / 2 (the earlier values follow it to 2 %).
export const highCut = [
  { label: 1500,  cMicro: 0.42,  lMilli: 52 },
  { label: 2000,  cMicro: 0.32,  lMilli: 39 },
  { label: 3000,  cMicro: 0.21,  lMilli: 26 },
  { label: 4000,  cMicro: 0.15,  lMilli: 20 },
  { label: 5000,  cMicro: 0.12,  lMilli: 16 },
  { label: 6000,  cMicro: 0.11,  lMilli: 13 },
  { label: 8000,  cMicro: 0.08,  lMilli: 10 },
  { label: 10000, cMicro: 0.063, lMilli: 8 },
  { label: 12000, cMicro: 0.053, lMilli: 6.5 },
  { label: 15000, cMicro: 0.039, lMilli: 0.5 * 500 * 500 * 0.039e-6 * 1e3 },
];

const mul = (a, b) => [
  [a[0][0].mul(b[0][0]).add(a[0][1].mul(b[1][0])), a[0][0].mul(b[0][1]).add(a[0][1].mul(b[1][1]))],
  [a[1][0].mul(b[0][0]).add(a[1][1].mul(b[1][0])), a[1][0].mul(b[0][1]).add(a[1][1].mul(b[1][1]))],
];

// A tiny complex number class, so the file needs no libraries.
class C {
  constructor(re, im = 0) { this.re = re; this.im = im; }
  add(o) { return new C(this.re + o.re, this.im + o.im); }
  mul(o) { return new C(this.re * o.re - this.im * o.im, this.re * o.im + this.im * o.re); }
  inv() { const d = this.re * this.re + this.im * this.im; return new C(this.re / d, -this.im / d); }
  abs() { return Math.hypot(this.re, this.im); }
}
const series = z => [[new C(1), z], [new C(0), new C(1)]];
const shunt = y => [[new C(1), new C(0)], [y, new C(1)]];

// The voltage transfer (dB) from a source of sourceOhms to a load of loadOhms through a ladder, relative to the same source
// and load joined directly (a loss of 6 dB), so a lossless pass band reads 0 dB: the unit's "insertion loss: zero".
function transferDb(elements, hz) {
  const w = 2 * Math.PI * hz;
  let m = [[new C(1), new C(0)], [new C(0), new C(1)]];
  for (const e of elements) {
    const z = e.kind === 'C' ? new C(0, -1 / (w * e.value)) : new C(0, w * e.value);
    m = mul(m, e.where === 'series' ? series(z) : shunt(z.inv()));
  }
  // V_load / V_source = R_L / (A R_L + B + R_S (C R_L + D))
  const rl = new C(loadOhms), rs = new C(sourceOhms);
  const den = m[0][0].mul(rl).add(m[0][1]).add(rs.mul(m[1][0].mul(rl).add(m[1][1])));
  const h = rl.mul(den.inv()).abs();
  return 20 * Math.log10(h / (loadOhms / (loadOhms + sourceOhms)));
}

export function lowCutElements(p) {
  const c = p.cMicro * 1e-6, l = p.lMilli * 1e-3;
  return [{ kind: 'C', where: 'series', value: c }, { kind: 'L', where: 'shunt', value: l }, { kind: 'C', where: 'series', value: c }];
}
export function highCutElements(p) {
  const c = p.cMicro * 1e-6, l = p.lMilli * 1e-3;
  return [{ kind: 'L', where: 'series', value: l }, { kind: 'C', where: 'shunt', value: c }, { kind: 'L', where: 'series', value: l }];
}

export const lowCutDb = (p, hz) => transferDb(lowCutElements(p), hz);
export const highCutDb = (p, hz) => transferDb(highCutElements(p), hz);

// The frequency at which a section is 3.01 dB down, found by bisection (the pass band is flat at 0 dB).
export function cornerHz(kind, p) {
  const f = kind === 'low' ? lowCutDb : highCutDb;
  let lo = 1, hi = 200000;
  for (let i = 0; i < 200; i++) {
    const mid = Math.sqrt(lo * hi);
    const down = -f(p, mid) > 3.0103;
    if (kind === 'low' ? down : !down) lo = mid; else hi = mid;
  }
  return Math.sqrt(lo * hi);
}

// How far the section is down (dB, positive) at 'ratio' times its own corner, above it for the high cut, below it for the low cut.
export function attenuationAt(kind, p, ratio) {
  const corner = cornerHz(kind, p);
  return kind === 'low' ? -lowCutDb(p, corner / ratio) : -highCutDb(p, corner * ratio);
}
