//==============================================================================
// MeloWave Tune - standalone DSP tests (no JUCE, no GUI).
// Build: see CMake option MELOWAVE_TUNE_BUILD_TESTS, or compile directly:
//   g++ -std=c++17 -O2 -I Source tests/engine_test.cpp -o engine_test
// Exit code 0 = all tests passed.
//==============================================================================

#include <cmath>
#include <cstdio>
#include <vector>

#include "DSP/PitchShifter.h"
#include "DSP/ScaleQuantizer.h"
#include "DSP/TuneEngine.h"
#include "DSP/YinDetector.h"

using namespace mwtune;

static int failures = 0;

static void check (bool ok, const char* name, double measured, double expected, double tolerance)
{
    std::printf ("[%s] %-46s measured=%9.3f expected=%9.3f (tol %.3f)\n",
                 ok ? "PASS" : "FAIL", name, measured, expected, tolerance);
    if (! ok) ++failures;
}

// Simple autocorrelation pitch measurement, used only to verify test outputs.
static float autocorrPitch (const std::vector<float>& x, double sr, float minHz, float maxHz)
{
    const int tauMin = (int) (sr / maxHz);
    const int tauMax = std::min ((int) (sr / minHz), (int) x.size() / 2);
    int bestTau = -1;
    double best = -1.0e18;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        double acc = 0.0;
        const int n = (int) x.size() - tau;
        for (int i = 0; i < n; ++i)
            acc += (double) x[(size_t) i] * (double) x[(size_t) (i + tau)];
        acc /= (double) n;
        if (acc > best) { best = acc; bestTau = tau; }
    }
    if (bestTau <= 0) return 0.0f;
    return (float) (sr / (double) bestTau);
}

static std::vector<float> makeSine (double sr, float freq, int numSamples, float amp = 0.5f)
{
    std::vector<float> x ((size_t) numSamples);
    for (int i = 0; i < numSamples; ++i)
        x[(size_t) i] = amp * (float) std::sin (6.283185307179586 * (double) freq * i / sr);
    return x;
}

// Harmonic-rich tone (closer to a voice than a pure sine).
static std::vector<float> makeHarmonic (double sr, float freq, int numSamples)
{
    std::vector<float> x ((size_t) numSamples, 0.0f);
    const float amps[] = { 1.0f, 0.6f, 0.35f, 0.2f, 0.12f, 0.07f };
    for (int i = 0; i < numSamples; ++i)
    {
        float v = 0.0f;
        for (int h = 0; h < 6; ++h)
            v += amps[h] * (float) std::sin (6.283185307179586 * (double) freq * (h + 1) * i / sr);
        x[(size_t) i] = 0.35f * v;
    }
    return x;
}

int main()
{
    const double sr = 48000.0;

    // ---- YIN on pure sines -------------------------------------------------
    {
        YinDetector yin;
        yin.prepare (sr, 65.0f, 1600.0f, 2048);
        const int need = yin.getRequiredHistory();

        for (float f : { 220.0f, 440.0f, 110.0f, 329.63f })
        {
            auto x = makeSine (sr, f, need + 4800);
            PitchEstimate est {};
            for (int off = 0; off + need <= (int) x.size(); off += 480)
                est = yin.analyse (x.data() + off);
            const float cents = 1200.0f * std::log2 (est.frequencyHz / f);
            char name[64];
            std::snprintf (name, sizeof (name), "YIN sine %.1f Hz (cents err)", (double) f);
            check (est.voiced && std::abs (cents) < 5.0f, name, cents, 0.0, 5.0);
        }

        // silence must be unvoiced
        std::vector<float> silence ((size_t) need, 0.0f);
        auto est = yin.analyse (silence.data());
        check (! est.voiced, "YIN silence unvoiced", est.voiced ? 1 : 0, 0, 0);
    }

    // ---- Quantizer: C major ------------------------------------------------
    {
        ScaleQuantizer q;
        q.setKey (0); // C
        q.setScale (ScaleType::Major);

        // E4 = 64, F#4 (66) is not in C major -> nearest is F (65) or G (67)
        const int t1 = q.quantize (64.3f);
        check (t1 == 64, "Quantizer C major 64.3 -> E4", t1, 64, 0);

        q.reset();
        const int t2 = q.quantize (66.0f); // F#: equidistant F/G, either is valid
        check (t2 == 65 || t2 == 67, "Quantizer C major F# -> F or G", t2, 65, 2);

        q.reset();
        const int t3 = q.quantize (69.45f); // A4 +45 cents -> A4
        check (t3 == 69, "Quantizer C major 69.45 -> A4", t3, 69, 0);

        // hysteresis: start on A4, drift to 69.55 (closer to B? no: B=71,
        // midpoint 70) -> stays A; drift to 70.4 -> switches to B only when
        // clearly closer (70.4 is 0.6 from B, 1.4 from A -> switch)
        q.reset();
        q.quantize (69.0f);
        const int stay = q.quantize (69.6f);
        check (stay == 69, "Hysteresis holds A4 at 69.6", stay, 69, 0);
        const int sw = q.quantize (70.4f);
        check (sw == 71, "Hysteresis switches to B4 at 70.4", sw, 71, 0);

        // A natural minor: G# (68) not in scale -> G (67) or A (69)
        ScaleQuantizer qm;
        qm.setKey (9); // A
        qm.setScale (ScaleType::NaturalMinor);
        const int tm = qm.quantize (68.0f);
        check (tm == 67 || tm == 69, "Quantizer A minor G# -> G or A", tm, 67, 2);
    }

    // ---- PSOLA: +12 and -12 semitones, measured by autocorrelation ---------
    for (float ratio : { 2.0f, 0.5f, 1.0f })
    {
        PsolaShifter sh;
        sh.prepare (sr, 65.0f);
        const float f0 = 220.0f;
        sh.setPeriod ((float) (sr / f0));
        sh.setRatio (ratio);
        sh.setFormantFactor (1.0f);

        const int n = (int) sr; // 1 s
        auto in = makeHarmonic (sr, f0, n);
        std::vector<float> out ((size_t) n, 0.0f);
        sh.process (in.data(), nullptr, out.data(), nullptr, n);

        // measure on the last half second (steady state)
        std::vector<float> tail (out.begin() + n / 2, out.end());
        const float measured = autocorrPitch (tail, sr, 80.0f, 1200.0f);
        const float expected = f0 * ratio;
        const float cents = 1200.0f * std::log2 (measured / expected);
        char name[64];
        std::snprintf (name, sizeof (name), "PSOLA ratio %.2f (cents err)", (double) ratio);
        check (std::abs (cents) < 25.0f, name, cents, 0.0, 25.0);

        // level sanity: output RMS within 6 dB of input RMS
        double inSq = 0, outSq = 0;
        for (int i = n / 2; i < n; ++i)
        {
            inSq += (double) in[(size_t) i] * in[(size_t) i];
            outSq += (double) out[(size_t) i] * out[(size_t) i];
        }
        const double ratioDb = 10.0 * std::log10 (outSq / inSq);
        std::snprintf (name, sizeof (name), "PSOLA ratio %.2f level (dB)", (double) ratio);
        check (std::abs (ratioDb) < 6.0, name, ratioDb, 0.0, 6.0);
    }

    // ---- Full engine: 45-cents-sharp A4 in C major -> corrected to A4 ------
    {
        TuneEngine engine;
        engine.prepare (sr, 512);
        EngineParams p;
        p.keyRoot = 0;
        p.scale = ScaleType::Major;
        p.voice = VoiceType::AltoTenor;
        p.mode = EngineMode::Studio;
        p.retuneMs = 30.0f;
        p.amount = 1.0f;
        p.humanize = 0.0f;
        p.mix = 1.0f;
        engine.setParams (p);

        const float sharpA = 440.0f * std::pow (2.0f, 45.0f / 1200.0f);
        const int n = (int) (sr * 1.5);
        auto in = makeHarmonic (sr, sharpA, n);
        std::vector<float> out ((size_t) n, 0.0f);
        for (int off = 0; off < n; off += 512)
        {
            const int chunk = std::min (512, n - off);
            engine.process (in.data() + off, nullptr, out.data() + off, nullptr, chunk);
        }

        std::vector<float> tail (out.begin() + n - (int) (sr * 0.5), out.end());
        const float measured = autocorrPitch (tail, sr, 200.0f, 900.0f);
        const float centsFromA = 1200.0f * std::log2 (measured / 440.0f);
        check (std::abs (centsFromA) < 12.0f,
               "Engine corrects +45c A4 -> A4 (cents)", centsFromA, 0.0, 12.0);
        std::printf ("       latency: %d samples (%.1f ms @ 48 kHz)\n",
                     engine.getLatencySamples(),
                     1000.0 * engine.getLatencySamples() / sr);
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
