//==============================================================================
// MeloWave Tune - YIN pitch detector (original implementation)
//
// Implementation of the YIN algorithm as published by de Cheveigne & Kawahara
// (2002), "YIN, a fundamental frequency estimator for speech and music".
// Written from the paper's description for MeloWave Tune; no third-party code.
//
// Method: difference function -> cumulative mean normalized difference
// function (CMNDF) -> absolute-threshold search -> parabolic interpolation.
//==============================================================================

#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace mwtune
{

struct PitchEstimate
{
    float frequencyHz = 0.0f;   // 0 when unvoiced
    float confidence  = 0.0f;   // 0..1 (1 = perfectly periodic)
    bool  voiced      = false;
    float rmsDb       = -120.0f;
};

class YinDetector
{
public:
    void prepare (double sampleRate, float minFreqHz, float maxFreqHz, int windowSize)
    {
        sr = sampleRate;
        tauMin = std::max (2, (int) std::floor (sr / (double) maxFreqHz));
        tauMax = std::min (windowSize, (int) std::ceil (sr / (double) minFreqHz));
        window = std::clamp (windowSize, 256, 4096);
        if (tauMax >= window)
            tauMax = window - 1;

        cmndf.assign ((size_t) tauMax + 2, 0.0f);
        history.assign ((size_t) (window + tauMax + 2), 0.0f);
        reset();
    }

    void reset()
    {
        medianBuffer.clear();
        lastGoodFreq = 0.0f;
    }

    void setMedianLength (int n) { medianLength = std::clamp (n, 1, 9); }

    // Analyse the most recent (window + tauMax) samples.
    // `samples` must point to at least window + tauMax values, oldest first.
    PitchEstimate analyse (const float* samples)
    {
        PitchEstimate result;

        // RMS / silence gate
        double sumSq = 0.0;
        const int total = window + tauMax;
        for (int i = 0; i < total; ++i)
            sumSq += (double) samples[i] * (double) samples[i];

        const float rms = (float) std::sqrt (sumSq / (double) total);
        result.rmsDb = 20.0f * std::log10 (std::max (rms, 1.0e-9f));
        if (result.rmsDb < -55.0f)
            return result;

        // Step 1+2: difference function and CMNDF
        cmndf[0] = 1.0f;
        double runningSum = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double diff = 0.0;
            const float* a = samples;
            const float* b = samples + tau;
            for (int j = 0; j < window; ++j)
            {
                const double d = (double) a[j] - (double) b[j];
                diff += d * d;
            }
            runningSum += diff;
            cmndf[(size_t) tau] = (runningSum > 0.0)
                ? (float) (diff * (double) tau / runningSum)
                : 1.0f;
        }

        // Step 3: absolute threshold search
        constexpr float threshold = 0.15f;
        int tauEstimate = -1;
        for (int tau = tauMin; tau <= tauMax; ++tau)
        {
            if (cmndf[(size_t) tau] < threshold)
            {
                // walk to the local minimum
                while (tau + 1 <= tauMax && cmndf[(size_t) tau + 1] < cmndf[(size_t) tau])
                    ++tau;
                tauEstimate = tau;
                break;
            }
        }

        if (tauEstimate < 0)
        {
            // fall back to the global minimum if it is convincing enough
            float best = 1.0f;
            for (int tau = tauMin; tau <= tauMax; ++tau)
            {
                if (cmndf[(size_t) tau] < best)
                {
                    best = cmndf[(size_t) tau];
                    tauEstimate = tau;
                }
            }
            if (best > 0.30f)
                return result; // unvoiced / aperiodic
        }

        // Step 4: parabolic interpolation around the minimum
        float refinedTau = (float) tauEstimate;
        if (tauEstimate > 1 && tauEstimate < tauMax)
        {
            const float y0 = cmndf[(size_t) tauEstimate - 1];
            const float y1 = cmndf[(size_t) tauEstimate];
            const float y2 = cmndf[(size_t) tauEstimate + 1];
            const float denom = y0 - 2.0f * y1 + y2;
            if (std::abs (denom) > 1.0e-12f)
                refinedTau += 0.5f * (y0 - y2) / denom;
        }

        float freq = (float) (sr / (double) refinedTau);
        result.confidence = std::clamp (1.0f - cmndf[(size_t) tauEstimate], 0.0f, 1.0f);

        // Median smoothing against octave glitches
        medianBuffer.push_back (freq);
        if ((int) medianBuffer.size() > medianLength)
            medianBuffer.erase (medianBuffer.begin());

        if (medianBuffer.size() >= 3)
        {
            std::vector<float> sorted = medianBuffer;
            std::sort (sorted.begin(), sorted.end());
            freq = sorted[sorted.size() / 2];
        }

        result.frequencyHz = freq;
        result.voiced = true;
        lastGoodFreq = freq;
        return result;
    }

    int getRequiredHistory() const { return window + tauMax; }
    int getTauMax() const { return tauMax; }
    float getLastGoodFreq() const { return lastGoodFreq; }

private:
    double sr = 48000.0;
    int tauMin = 2;
    int tauMax = 512;
    int window = 1024;
    int medianLength = 5;
    float lastGoodFreq = 0.0f;
    std::vector<float> cmndf;
    std::vector<float> history;
    std::vector<float> medianBuffer;
};

} // namespace mwtune
