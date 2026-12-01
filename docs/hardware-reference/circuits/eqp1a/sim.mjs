// AC analysis of the EQP-1A passive network (topology from the Gyraf and RecPro drawings, and the SMC 2024 paper).
// Series chain from the source to ground:
//   source (Rs) -> A -> [B = (1-hb) Rbh] -> P -> [ D = hb Rbh  ||  (C1 + L1 + Rq + Rcoil) ] -> X
//   X -> Y through two parallel branches:
//        E = (1-hc) Rch  then  F = hc Rch || (Chc + Rhc)            (high cut)
//        H = Clo1 || (lc Rcl)  then R2  then (output node T)  then R3   (low cut; the output is taken at T)
//   Y -> ground: J = (lb Rbl) || Clo2                                  (low boost)
//   output load RL from T to ground.
// Pot positions run 0 (no effect) to 1 (most effect).
const C = (re, im = 0) => ({ re, im });
const add = (a, b) => C(a.re + b.re, a.im + b.im), sub = (a, b) => C(a.re - b.re, a.im - b.im);
const mul = (a, b) => C(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re);
const div = (a, b) => { const d = b.re * b.re + b.im * b.im; return C((a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d); };
const inv = a => div(C(1), a);
const par = (a, b) => div(mul(a, b), add(a, b));
const absdB = a => 20 * Math.log10(Math.hypot(a.re, a.im));
const tiny = 1e-6;   // a pot at an end is a few micro-ohms, never exactly zero (keeps the solve regular)

function solve(Y, I) {   // complex Gaussian elimination
  const n = I.length; Y = Y.map(r => r.slice()); I = I.slice();
  for (let k = 0; k < n; k++) {
    let p = k; for (let r = k + 1; r < n; r++) if (Math.hypot(Y[r][k].re, Y[r][k].im) > Math.hypot(Y[p][k].re, Y[p][k].im)) p = r;
    [Y[k], Y[p]] = [Y[p], Y[k]]; [I[k], I[p]] = [I[p], I[k]];
    for (let r = k + 1; r < n; r++) { const f = div(Y[r][k], Y[k][k]); for (let c = k; c < n; c++) Y[r][c] = sub(Y[r][c], mul(f, Y[k][c])); I[r] = sub(I[r], mul(f, I[k])); }
  }
  const x = new Array(n);
  for (let k = n - 1; k >= 0; k--) { let s = I[k]; for (let c = k + 1; c < n; c++) s = sub(s, mul(Y[k][c], x[c])); x[k] = div(s, Y[k][k]); }
  return x;
}

export function response(v, s, f) {
  const w = 2 * Math.PI * f, jw = C(0, w);
  const Zc = c => inv(mul(jw, C(c))), Zl = l => mul(jw, C(l)), R = r => C(Math.max(r, tiny));
  // nodes: 0 A, 1 P, 2 X, 3 E1 (between E and F), 4 M (between H and R2), 5 T (output), 6 Y
  const N = 7, Y = Array.from({ length: N }, () => Array.from({ length: N }, () => C(0))), I = Array.from({ length: N }, () => C(0));
  const stamp = (a, b, z) => { const y = inv(z); if (a >= 0) Y[a][a] = add(Y[a][a], y); if (b >= 0) Y[b][b] = add(Y[b][b], y); if (a >= 0 && b >= 0) { Y[a][b] = sub(Y[a][b], y); Y[b][a] = sub(Y[b][a], y); } };
  // Norton source: 1 V behind Rs into node A
  stamp(0, -1, R(v.Rs)); I[0] = add(I[0], inv(R(v.Rs)));
  if (v.Rterm) stamp(0, -1, R(v.Rterm));
  stamp(0, 1, R((1 - s.hb) * v.Rbh));
  const hb = v.hb[s.hbIndex];
  const zLC = add(add(Zc(hb.C), Zl(hb.L)), R(v.RqMin + s.bw * v.Rq));
  stamp(1, 2, par(R(s.hb * v.Rbh), zLC));
  stamp(2, 3, R((1 - s.hc) * v.Rch));
  stamp(3, 6, par(R(s.hc * v.Rch), add(Zc(v.hc[s.hcIndex]), R(v.Rhc))));
  const lo = v.lo[s.loIndex];
  stamp(2, 4, par(Zc(lo.Ccut), R(s.lc * v.Rcl)));
  stamp(4, 5, R(v.R2));
  stamp(5, 6, R(v.R3));
  if (v.RL) stamp(5, -1, R(v.RL));
  stamp(6, -1, par(R(s.lb * v.Rbl), Zc(lo.Cboost)));
  return solve(Y, I)[5];
}

// The drawing: RecPro's EQP-1A passive section ("from the original Pulse Techniques schematic", 1997), with the
// low-frequency capacitors and resistors from Gyraf's drawing where RecPro's are ambiguous (see README.md).
export const drawing = {
  name: 'drawing',
  Rs: 600 / 2, Rterm: 0,   // see README: a 600-ohm source into the 600:600 input transformer and its 570-ohm termination, simplified
  Rbh: 10e3, Rch: 1e3, Rcl: 100e3, Rbl: 10e3, R2: 1e3, R3: 10e3, RL: 10e3,
  Rq: 2.5e3, RqMin: 0, Rhc: 75,
  hb: [ { f: 3000, C: 18e-9, L: 150e-3 }, { f: 4000, C: 18e-9, L: 82e-3 }, { f: 5000, C: 15e-9, L: 68e-3 },
        { f: 8000, C: 8.2e-9, L: 47e-3 }, { f: 10000, C: 8.2e-9, L: 33e-3 }, { f: 12000, C: 5.6e-9, L: 33e-3 }, { f: 16000, C: 3.3e-9, L: 27e-3 } ],
  hc: [ 150e-9, 47e-9 + 47e-9, 47e-9 ],   // 5, 10, 20 kHz
  lo: [ { f: 20, Ccut: 100e-9, Cboost: 2.2e-6 }, { f: 30, Ccut: 47e-9, Cboost: 1e-6 }, { f: 60, Ccut: 22e-9, Cboost: 470e-9 }, { f: 100, Ccut: 15e-9, Cboost: 330e-9 } ],
};

// The SMC 2024 model's adjusted values (fitted by its authors to Sound On Sound's measurements of the 2019 reissue).
export const fitted = {
  ...drawing, name: 'smc2024-fitted', Rs: 1e-3, RL: 0,
  Rbh: 12e3, Rcl: 110e3, Rbl: 8.2e3, Rq: 3.9e3, RqMin: 390, Rhc: 91,
  hb: drawing.hb.map(b => { const c = Math.sqrt(1 / (12e6 * (2 * Math.PI * b.f) ** 2)); return { f: b.f, C: c, L: 12e6 * c }; }),
  hc: [ 270e-9, 135e-9, 68e-9 ],
  lo: [ 2.2e-6, 1.1e-6, 560e-9, 330e-9 ].map((c, i) => ({ f: drawing.lo[i].f, Ccut: c / 30, Cboost: c })),
};

export const flat = { hb: 0, hbIndex: 3, bw: 0.5, hc: 0, hcIndex: 1, lc: 0, lb: 0, loIndex: 2 };
// Response relative to the flat setting, in dB.
export function relDb(v, s, f) { return absdB(response(v, s, f)) - absdB(response(v, flat, 1000)); }
export const freqs = (n = 121) => Array.from({ length: n }, (_, i) => 20 * Math.pow(1000, i / (n - 1)));

if (process.argv[1] && process.argv[1].endsWith('sim.mjs')) {
  for (const v of [drawing, fitted]) {
    const lossDb = absdB(response(v, flat, 1000));
    console.log(`\n== ${v.name}: insertion loss ${lossDb.toFixed(2)} dB; flat 20 Hz..20 kHz spread ${(Math.max(...freqs().map(f => relDb(v, flat, f))) - Math.min(...freqs().map(f => relDb(v, flat, f)))).toFixed(3)} dB`);
    const peak = (s, lo, hi, sign = 1) => { let best = -1e9, bf = 0; for (const f of freqs(600)) if (f >= lo && f <= hi) { const d = sign * relDb(v, s, f); if (d > best) { best = d; bf = f; } } return [sign * best, bf]; };
    for (let i = 0; i < 4; i++) {
      const fb = v.lo[i].f;
      const [b] = peak({ ...flat, lb: 1, loIndex: i }, 10, 20000);
      const [c] = peak({ ...flat, lc: 1, loIndex: i }, 10, 20000, -1);
      const both = { ...flat, lb: 1, lc: 1, loIndex: i };
      const [bp, bpf] = peak(both, 10, 20000), [bd, bdf] = peak(both, 10, 20000, -1);
      console.log(`low ${fb} Hz: max boost ${b.toFixed(1)} dB, max cut ${c.toFixed(1)} dB; both full: +${bp.toFixed(1)} dB at ${bpf.toFixed(0)} Hz, ${bd.toFixed(1)} dB at ${bdf.toFixed(0)} Hz`);
    }
    for (let i = 0; i < 7; i++) {
      const [sharp, sf] = peak({ ...flat, hb: 1, hbIndex: i, bw: 0 }, 500, 20000), [broad, bf] = peak({ ...flat, hb: 1, hbIndex: i, bw: 1 }, 500, 20000);
      console.log(`high boost ${v.hb[i].f}: sharp +${sharp.toFixed(1)} dB at ${sf.toFixed(0)} Hz, broad +${broad.toFixed(1)} dB at ${bf.toFixed(0)} Hz`);
    }
    for (let i = 0; i < 3; i++) console.log(`high cut ${[5, 10, 20][i]}k: at 20 kHz ${relDb(v, { ...flat, hc: 1, hcIndex: i }, 20000).toFixed(1)} dB, -3 dB near ${freqs(600).find(f => relDb(v, { ...flat, hc: 1, hcIndex: i }, f) < -3)?.toFixed(0)} Hz`);
  }
}

// --- The panel's dB values as pot positions (the same rule as pultec-eq/Source/PassiveCircuit.h) ---------------------
// Each knob's dB is what it does on its own, with every other control at zero: Low Boost and Low Cut at 0.1 Hz; High Boost
// at its resonance at the sharpest Bandwidth; High Cut at 1 MHz. A value the circuit cannot reach turns the pot to its end.
export const resonanceHz = (v, i) => 1 / (2 * Math.PI * Math.sqrt(v.hb[i].L * v.hb[i].C));
function potFor(dbAt, db) {
  if (db <= 0) return 0;
  if (dbAt(1) <= db) return 1;
  let lo = 0, hi = 1;
  for (let k = 0; k < 60; k++) { const m = (lo + hi) / 2; if (dbAt(m) < db) lo = m; else hi = m; }
  return (lo + hi) / 2;
}
// panel: { loIndex, lowBoost, lowCut, hbIndex, highBoost, bw (0..1), hcIndex, highCut } in dB.
export function panelPots(v, panel) {
  const s = { ...flat, loIndex: panel.loIndex ?? flat.loIndex, hbIndex: panel.hbIndex ?? flat.hbIndex, hcIndex: panel.hcIndex ?? flat.hcIndex, bw: panel.bw ?? flat.bw };
  s.lb = potFor(p => relDb(v, { ...flat, loIndex: s.loIndex, lb: p }, 0.1), panel.lowBoost ?? 0);
  s.lc = potFor(p => -relDb(v, { ...flat, loIndex: s.loIndex, lc: p }, 0.1), panel.lowCut ?? 0);
  s.hb = potFor(p => relDb(v, { ...flat, hbIndex: s.hbIndex, hb: p, bw: 0 }, resonanceHz(v, s.hbIndex)), panel.highBoost ?? 0);
  s.hc = potFor(p => -relDb(v, { ...flat, hcIndex: s.hcIndex, hc: p }, 1e6), panel.highCut ?? 0);
  return s;
}
