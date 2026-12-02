// HW-01 / BUS-02 (audio-plugins#410): the Auto release network of the SSL G series bus compressor, from the "Compressor Time
// Constants" drawing 82E27 (CF82E27-710-7911-0) as redrawn by Gyraf. See README.md for each value and where it is on the drawing.
// Nothing here is a measurement of a unit.
//
//   control voltage node T --[C1 in parallel with R7]--> node M --[C2 in parallel with R8]--> ground,  R13 from T to ground
//
// The gain cell is decibel-linear, so the voltage at T is the gain reduction in dB and the network behaves the same at any depth.

export const drawing = {
  name: 'drawing',
  C1: 0.47e-6,   // "C1 .47"
  R7: 91e3,      // "91K R7", across C1
  C2: 6.8e-6,    // "C2 6u8"
  R8: 750e3,     // "750K R8", across C2
  R13: 3.3e6,    // "3M3 R13", from the timing node to ground
};

// The passive network's two time constants (seconds): the eigenvalues of the two-capacitor system, found by the quadratic formula,
// so they share nothing with the engine's closed-form step.
export function timeConstants(v = drawing) {
  // States: v1 across C1, v2 across C2 (the voltage at M). The current through the series branch is i = -(v1 + v2) / R13.
  //   C1 v1' = i - v1/R7   C2 v2' = i - v2/R8
  const a = [[(-1 / v.R13 - 1 / v.R7) / v.C1, (-1 / v.R13) / v.C1], [(-1 / v.R13) / v.C2, (-1 / v.R13 - 1 / v.R8) / v.C2]];
  const tr = a[0][0] + a[1][1], det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
  const d = Math.sqrt(tr * tr / 4 - det);
  return { fast: -1 / (tr / 2 - d), slow: -1 / (tr / 2 + d) };
}

// The time constants of the four fixed release positions (R times 0.47 uF, with R13 across them), for comparison with the
// panel's labels. The values are on the drawing: C3 to C6 are 0.47 uF; R9 1.2 MOhm, R10 560 kOhm, R11 270 kOhm, R12 180 kOhm.
export const fixedPositions = [
  { label: 1.2, R: 1.2e6 }, { label: 0.6, R: 560e3 }, { label: 0.3, R: 270e3 }, { label: 0.1, R: 180e3 },
];
export function fixedTimeConstant(p, v = drawing) {
  const r = 1 / (1 / p.R + 1 / v.R13);
  return r * 0.47e-6;
}

// Hold a reduction of 1 (any depth: the network is linear) for 'holdSeconds' with the node following it (the engine's attack is
// fast beside the network's), then let go: the time for the node to fall to 'fraction' of what it was. Fine steps; exact enough.
export function releaseTime(holdSeconds, fraction, v = drawing, dt = 2e-5) {
  let v1 = 0;
  const steps = Math.round(holdSeconds / dt);
  // The node jumps to 1: C1 takes C2 / (C1 + C2) of the jump at once; afterwards the node is held at 1.
  v1 = v.C2 / (v.C1 + v.C2);
  for (let i = 0; i < steps; i++) v1 += ((1 / v.R8 - v1 * (1 / v.R8 + 1 / v.R7)) / (v.C1 + v.C2)) * dt;
  let v2 = 1 - v1, time = 0;
  while (time < 120) {
    const i = -(v1 + v2) / v.R13;
    v1 += ((i - v1 / v.R7) / v.C1) * dt;
    v2 += ((i - v2 / v.R8) / v.C2) * dt;
    time += dt;
    const level = v1 + v2;
    if (level <= fraction) return time;
  }
  return Infinity;
}
