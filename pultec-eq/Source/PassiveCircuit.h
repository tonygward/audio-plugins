#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <complex>

// PEQ-07 (audio-plugins#408, HW-01 step 2): the Tone Shaper as the Pultec EQP-1A's passive network.
//
// The network, its values and where each value comes from are in docs/hardware-reference/circuits/eqp1a/README.md;
// sim.mjs there is the same network in JavaScript, and the reference tests check this code against its figures.
// In series from the source to ground:
//   source (Rs) -> A -> [(1 - hb) Rbh] -> P -> [hb Rbh || (C1 + L1 + Rq bw)] -> X
//   X -> Y through two branches in parallel:
//        [(1 - hc) Rch] -> E -> [hc Rch || (Chc + Rhc)]                   (high cut)
//        [Clo1 || lc Rcl] -> M -> R2 -> T (the output) -> R3                (low cut)
//   Y -> ground: [lb Rbl || Clo2]                                         (low boost)
//   RL from T to ground (the interstage transformer).
// Pot positions run from 0 (no effect) to 1 (most effect).
//
// Audio runs sample by sample through a nodal solve with trapezoidal companion models (the bilinear transform). The high
// boost's coil and capacitor are pre-warped at their resonance, so it lands exactly on its frequency, and widened by the
// factor that makes the digital curve match the analogue one an octave below the peak: the bilinear transform squeezes a
// resonance near Nyquist, which would otherwise make a 16 kHz boost at 44.1 kHz far narrower than the circuit's.
// The matrix is refactored only when a pot moves. Nothing here allocates, locks or logs; there is no latency.
namespace SongsmithPassive::Circuit
{
    // --- The values (the drawing reading; see the README) ------------------------------------------------------------
    inline constexpr double Rs = 300.0, RL = 10.0e3;
    inline constexpr double Rbh = 10.0e3, Rch = 1.0e3, Rcl = 100.0e3, Rbl = 10.0e3, R2 = 1.0e3, R3 = 10.0e3;
    inline constexpr double Rq = 2.5e3, Rhc = 75.0;
    struct HighBoostPart { double C, L; };
    inline constexpr std::array<HighBoostPart, 7> highBoostParts { {
        { 18.0e-9, 150.0e-3 }, { 18.0e-9, 82.0e-3 }, { 15.0e-9, 68.0e-3 }, { 8.2e-9, 47.0e-3 },
        { 8.2e-9, 33.0e-3 },   { 5.6e-9, 33.0e-3 },  { 3.3e-9, 27.0e-3 } } };
    inline constexpr std::array<double, 3> highCutC { 150.0e-9, 94.0e-9, 47.0e-9 };   // 5, 10, 20 kHz
    inline constexpr std::array<double, 4> lowCutC  { 100.0e-9, 47.0e-9, 22.0e-9, 15.0e-9 };
    inline constexpr std::array<double, 4> lowBoostC { 2.2e-6, 1.0e-6, 470.0e-9, 330.0e-9 };
    inline constexpr double potEnd = 1.0e-2;   // a pot turned to its end is a hundredth of an ohm, never exactly zero

    // Where the knobs are, and the switches.
    struct Pots
    {
        double lowBoost = 0.0, lowCut = 0.0, highBoost = 0.0, highCut = 0.0, bandwidth = 0.5;   // 0..1
        int lowIndex = 2, highBoostIndex = 3, highCutIndex = 1;
    };

    inline double resonanceHz (int highBoostIndex) noexcept
    {
        const auto& p = highBoostParts[(size_t) juce::jlimit (0, 6, highBoostIndex)];
        return 1.0 / (2.0 * juce::MathConstants<double>::pi * std::sqrt (p.L * p.C));
    }

    // The 'per-element s' for each kind of reactive element: jw for the analogue network, or the bilinear transform's
    // k (1 - z^-1) / (1 + z^-1) with each element's own pre-warped k for the digital one.
    struct SValues { std::complex<double> highBoost, highCut, low; };

    constexpr int numNodes = 7;   // A P X E M T Y
    enum Node { A = 0, P, X, E, M, T, Y };

    // The output voltage at T for a 1 V source, at the given s values (complex nodal analysis).
    // lcScale widens (below 1) or narrows the high boost's resonance without moving it: the coil times lcScale and the
    // capacitor divided by it (the digital network uses it to undo the bilinear transform's narrowing near Nyquist).
    inline std::complex<double> transfer (const Pots& k, const SValues& s, double lcScale = 1.0) noexcept
    {
        using cd = std::complex<double>;
        std::array<std::array<cd, numNodes>, numNodes> G {};
        std::array<cd, numNodes> I {};
        auto stampY = [&G] (int a, int b, cd y)
        {
            if (a >= 0) G[(size_t) a][(size_t) a] += y;
            if (b >= 0) G[(size_t) b][(size_t) b] += y;
            if (a >= 0 && b >= 0) { G[(size_t) a][(size_t) b] -= y; G[(size_t) b][(size_t) a] -= y; }
        };
        auto R = [] (double r) { return cd (juce::jmax (r, potEnd), 0.0); };
        const auto& hb = highBoostParts[(size_t) k.highBoostIndex];

        stampY (A, -1, 1.0 / R (Rs)); I[A] += 1.0 / Rs;
        stampY (A, P, 1.0 / R ((1.0 - k.highBoost) * Rbh));
        stampY (P, X, 1.0 / R (k.highBoost * Rbh) + 1.0 / (1.0 / (s.highBoost * (hb.C / lcScale)) + s.highBoost * (hb.L * lcScale) + R (k.bandwidth * Rq)));
        stampY (X, E, 1.0 / R ((1.0 - k.highCut) * Rch));
        stampY (E, Y, 1.0 / R (k.highCut * Rch) + 1.0 / (1.0 / (s.highCut * highCutC[(size_t) k.highCutIndex]) + R (Rhc)));
        stampY (X, M, s.low * lowCutC[(size_t) k.lowIndex] + 1.0 / R (k.lowCut * Rcl));
        stampY (M, T, 1.0 / R (R2));
        stampY (T, Y, 1.0 / R (R3));
        stampY (T, -1, 1.0 / R (RL));
        stampY (Y, -1, s.low * lowBoostC[(size_t) k.lowIndex] + 1.0 / R (k.lowBoost * Rbl));

        // Gaussian elimination with partial pivoting (7 x 7).
        for (int c = 0; c < numNodes; ++c)
        {
            int p = c;
            for (int r = c + 1; r < numNodes; ++r)
                if (std::abs (G[(size_t) r][(size_t) c]) > std::abs (G[(size_t) p][(size_t) c])) p = r;
            std::swap (G[(size_t) c], G[(size_t) p]); std::swap (I[(size_t) c], I[(size_t) p]);
            for (int r = c + 1; r < numNodes; ++r)
            {
                const cd f = G[(size_t) r][(size_t) c] / G[(size_t) c][(size_t) c];
                for (int q = c; q < numNodes; ++q) G[(size_t) r][(size_t) q] -= f * G[(size_t) c][(size_t) q];
                I[(size_t) r] -= f * I[(size_t) c];
            }
        }
        std::array<cd, numNodes> v {};
        for (int r = numNodes - 1; r >= 0; --r)
        {
            cd sum = I[(size_t) r];
            for (int q = r + 1; q < numNodes; ++q) sum -= G[(size_t) r][(size_t) q] * v[(size_t) q];
            v[(size_t) r] = sum / G[(size_t) r][(size_t) r];
        }
        return v[T];
    }

    inline SValues analogue (double hz) noexcept
    {
        const std::complex<double> jw (0.0, 2.0 * juce::MathConstants<double>::pi * hz);
        return { jw, jw, jw };
    }

    // The level with every control at zero (the network's insertion loss, the same at every frequency).
    inline double flatLevel() noexcept { return std::abs (transfer (Pots {}, analogue (1000.0))); }

    // Response in dB relative to the flat setting, of the analogue network.
    inline double analogueDb (const Pots& k, double hz) noexcept
    {
        return 20.0 * std::log10 (std::abs (transfer (k, analogue (hz))) / flatLevel());
    }

    // --- The panel's dB values as pot positions ----------------------------------------------------------------------
    // Each knob's dB is what it does on its own, with every other control at zero:
    //   Low Boost and Low Cut: at the lowest frequencies (0.1 Hz, where the low capacitors no longer pass anything);
    //   High Boost: its peak at the sharpest Bandwidth (turning towards broad lowers it, as in the circuit);
    //   High Cut: at the highest frequencies (1 MHz, where the high-cut capacitor is a short).
    // Tables of dB against pot position are built once; a dB value is found in them by interpolation.
    class Taper
    {
    public:
        static constexpr int points = 257;

        Taper()
        {
            for (int i = 0; i < 4; ++i)
            {
                fill (lowBoost[(size_t) i], [i] (double p) { Pots k; k.lowIndex = i; k.lowBoost = p; return analogueDb (k, 0.1); });
                fill (lowCut[(size_t) i],   [i] (double p) { Pots k; k.lowIndex = i; k.lowCut = p;   return -analogueDb (k, 0.1); });
            }
            for (int i = 0; i < 7; ++i)
                fill (highBoost[(size_t) i], [i] (double p) { Pots k; k.highBoostIndex = i; k.highBoost = p; k.bandwidth = 0.0;
                                                              return analogueDb (k, resonanceHz (i)); });
            for (int i = 0; i < 3; ++i)
                fill (highCut[(size_t) i], [i] (double p) { Pots k; k.highCutIndex = i; k.highCut = p; return -analogueDb (k, 1.0e6); });
        }

        // A pot position for a dB value (0 at 0 dB; the pot's end if the circuit cannot reach the value).
        static double position (const std::array<double, points>& table, double db) noexcept
        {
            if (db <= 0.0) return 0.0;
            if (db >= table.back()) return 1.0;
            int lo = 0, hi = points - 1;
            while (hi - lo > 1)
            {
                const int mid = (lo + hi) / 2;
                (table[(size_t) mid] < db ? lo : hi) = mid;
            }
            const double t = (db - table[(size_t) lo]) / juce::jmax (1.0e-12, table[(size_t) hi] - table[(size_t) lo]);
            return (lo + t) / (double) (points - 1);
        }

        std::array<std::array<double, points>, 4> lowBoost {}, lowCut {};
        std::array<std::array<double, points>, 7> highBoost {};
        std::array<std::array<double, points>, 3> highCut {};

    private:
        template <typename Fn>
        static void fill (std::array<double, points>& t, Fn&& dbAt)
        {
            for (int i = 0; i < points; ++i)
                t[(size_t) i] = dbAt (i / (double) (points - 1));
            for (int i = 1; i < points; ++i)   // keep it rising, so the search is well defined
                t[(size_t) i] = juce::jmax (t[(size_t) i], t[(size_t) i - 1] + 1.0e-9);
        }
    };

    inline const Taper& taper()
    {
        static const Taper t;   // built once, the first time any engine is prepared (never on the audio thread)
        return t;
    }

    // --- The network in time ------------------------------------------------------------------------------------------
    class Network
    {
    public:
        void prepare (double sampleRate) noexcept { fs = sampleRate; gain = 1.0 / flatLevel(); setPots (pots, true); reset(); }

        void reset() noexcept
        {
            for (auto& m : memory)
                m = {};
        }

        // New pot positions or switches. The memory of each element is kept, so a pot glides without a click.
        void setPots (const Pots& k, bool force = false) noexcept
        {
            if (! force && sameAs (k))
                return;
            pots = k;
            build();
        }

        // In place, one channel's memory per channel index.
        double processSample (int channel, double x) noexcept
        {
            auto& m = memory[(size_t) juce::jlimit (0, 1, channel)];
            // Right-hand side: the source, then each reactive element's history as a current.
            std::array<double, numNodes> b {};
            b[A] = x / Rs;
            const double jHb = gHb * m.hbH, jHc = gHc * m.hcH;
            b[P] += jHb; b[X] -= jHb;
            b[E] += jHc; b[Y] -= jHc;
            const double jLc = gLc * m.lcV + m.lcI;   // low cut capacitor X-M
            b[X] += jLc; b[M] -= jLc;
            const double jLb = gLb * m.lbV + m.lbI;   // low boost capacitor Y-ground
            b[Y] += jLb;

            // Forward and back substitution through the factored matrix.
            for (int r = 0; r < numNodes; ++r)
                for (int q = 0; q < r; ++q)
                    b[(size_t) r] -= lu[(size_t) r][(size_t) q] * b[(size_t) q];
            for (int r = numNodes - 1; r >= 0; --r)
            {
                for (int q = r + 1; q < numNodes; ++q)
                    b[(size_t) r] -= lu[(size_t) r][(size_t) q] * b[(size_t) q];
                b[(size_t) r] /= lu[(size_t) r][(size_t) r];
            }
            const auto& v = b;

            // Update each element's memory from this sample's voltages.
            const double iHb = gHb * (v[P] - v[X] - m.hbH);
            const double vL = kHb * hbL * (iHb - m.hbI) - m.hbVL;
            const double vC = m.hbVC + (iHb + m.hbI) / (kHb * hbC);
            m.hbI = iHb; m.hbVL = vL; m.hbVC = vC;
            m.hbH = -kHb * hbL * m.hbI - m.hbVL + m.hbVC + m.hbI / (kHb * hbC);

            const double iHc = gHc * (v[E] - v[Y] - m.hcH);
            m.hcVC = m.hcVC + (iHc + m.hcI) / (kHc * hcC);
            m.hcI = iHc;
            m.hcH = m.hcVC + m.hcI / (kHc * hcC);

            const double vLc = v[X] - v[M];
            m.lcI = gLc * vLc - jLc; m.lcV = vLc;
            const double vLb = v[Y];
            m.lbI = gLb * vLb - jLb; m.lbV = vLb;

            const double y = v[T] * gain;
            return std::isfinite (y) ? y : 0.0;
        }

        // The digital response in dB at a frequency, relative to the flat setting (for tests and the curve).
        double responseDb (double hz) const noexcept
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * hz / fs;
            const std::complex<double> z1 = std::polar (1.0, -w);
            const auto bilinear = [&] (double k) { return k * (1.0 - z1) / (1.0 + z1); };
            return 20.0 * std::log10 (std::abs (transfer (pots, { bilinear (kHb), bilinear (kHc), bilinear (kLow) }, lcScale)) * gain);
        }

        const Pots& getPots() const noexcept { return pots; }

    private:
        struct Memory
        {
            double hbI = 0, hbVL = 0, hbVC = 0, hbH = 0;   // high boost branch: current, coil and capacitor voltages, history
            double hcI = 0, hcVC = 0, hcH = 0;              // high cut branch
            double lcI = 0, lcV = 0, lbI = 0, lbV = 0;      // low cut and low boost capacitors
        };

        bool sameAs (const Pots& k) const noexcept
        {
            return k.lowBoost == pots.lowBoost && k.lowCut == pots.lowCut && k.highBoost == pots.highBoost && k.highCut == pots.highCut
                && k.bandwidth == pots.bandwidth && k.lowIndex == pots.lowIndex && k.highBoostIndex == pots.highBoostIndex
                && k.highCutIndex == pots.highCutIndex;
        }

        static double prewarp (double hz, double sampleRate) noexcept
        {
            const double f = juce::jlimit (1.0, 0.45 * sampleRate, hz), w = 2.0 * juce::MathConstants<double>::pi * f;
            return w / std::tan (w / (2.0 * sampleRate));
        }

        void build() noexcept
        {
            const auto& hb = highBoostParts[(size_t) pots.highBoostIndex];
            hcC = highCutC[(size_t) pots.highCutIndex];
            const double f0 = juce::jlimit (1.0, 0.45 * fs, resonanceHz (pots.highBoostIndex));
            kHb = prewarp (f0, fs);
            // Match the resonance's shape an octave below it: there the analogue detuning is (1/2 - 2); the digital one is the
            // same expression at the warped frequency. Their ratio is how much to widen it (1 when the rate is high enough).
            {
                const double w0 = 2.0 * juce::MathConstants<double>::pi * f0, wr = 0.5 * w0;
                const double warped = kHb * std::tan (wr / (2.0 * fs));
                const double analogueDetune = wr / w0 - w0 / wr, digitalDetune = warped / w0 - w0 / warped;
                lcScale = juce::jlimit (0.05, 1.0, analogueDetune / digitalDetune);
            }
            hbC = hb.C / lcScale; hbL = hb.L * lcScale;
            // The high cut and the low capacitors act well below the sample rate (the high cut's corner is 1 to 4 kHz, whatever
            // its switch says), so they use the plain bilinear transform.
            kHc = 2.0 * fs;
            kLow = 2.0 * fs;

            const auto R = [] (double r) { return juce::jmax (r, potEnd); };
            gHb = 1.0 / (R (pots.bandwidth * Rq) + kHb * hbL + 1.0 / (kHb * hbC));
            gHc = 1.0 / (Rhc + 1.0 / (kHc * hcC));
            gLc = kLow * lowCutC[(size_t) pots.lowIndex];
            gLb = kLow * lowBoostC[(size_t) pots.lowIndex];

            std::array<std::array<double, numNodes>, numNodes> G {};
            auto stamp = [&G] (int a, int b, double y)
            {
                if (a >= 0) G[(size_t) a][(size_t) a] += y;
                if (b >= 0) G[(size_t) b][(size_t) b] += y;
                if (a >= 0 && b >= 0) { G[(size_t) a][(size_t) b] -= y; G[(size_t) b][(size_t) a] -= y; }
            };
            stamp (A, -1, 1.0 / Rs);
            stamp (A, P, 1.0 / R ((1.0 - pots.highBoost) * Rbh));
            stamp (P, X, 1.0 / R (pots.highBoost * Rbh) + gHb);
            stamp (X, E, 1.0 / R ((1.0 - pots.highCut) * Rch));
            stamp (E, Y, 1.0 / R (pots.highCut * Rch) + gHc);
            stamp (X, M, 1.0 / R (pots.lowCut * Rcl) + gLc);
            stamp (M, T, 1.0 / R2);
            stamp (T, Y, 1.0 / R3);
            stamp (T, -1, 1.0 / RL);
            stamp (Y, -1, 1.0 / R (pots.lowBoost * Rbl) + gLb);

            // LU without pivoting: the matrix is symmetric and diagonally dominant (resistors and positive conductances).
            lu = G;
            for (int c = 0; c < numNodes; ++c)
                for (int r = c + 1; r < numNodes; ++r)
                {
                    const double f = lu[(size_t) r][(size_t) c] / lu[(size_t) c][(size_t) c];
                    lu[(size_t) r][(size_t) c] = f;
                    for (int q = c + 1; q < numNodes; ++q)
                        lu[(size_t) r][(size_t) q] -= f * lu[(size_t) c][(size_t) q];
                }
        }

        double fs = 48000.0, gain = 1.0, lcScale = 1.0;
        Pots pots;
        double hbC = 0, hbL = 0, hcC = 0, kHb = 0, kHc = 0, kLow = 0;
        double gHb = 0, gHc = 0, gLc = 0, gLb = 0;
        std::array<std::array<double, numNodes>, numNodes> lu {};
        std::array<Memory, 2> memory {};
    };
}
