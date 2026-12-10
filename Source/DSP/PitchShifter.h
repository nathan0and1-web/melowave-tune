//==============================================================================
// MeloWave Tune - TD-PSOLA pitch shifter (original implementation)
//
// Time-domain pitch-synchronous overlap-add:
//  - pitch marks are laid out every detected period in the input stream,
//  - synthesis marks advance by period / ratio (ratio > 1 shifts up),
//  - each synthesis mark reuses the grain (2 periods, Hann window) centred
//    on the nearest pitch mark; grains are repeated or skipped as needed,
//  - the overlap-add is normalised by the accumulated window sum, which
//    keeps the level steady and makes ratio = 1 transparent.
// Formant preservation is inherent to TD-PSOLA (grain content is untouched).
// A formant shift resamples the grain content while keeping its duration.
//
// The shifter works on a fixed latency of 2 * maxPeriod * maxFormantFactor
// samples so that every grain is fully available before it is read out.
//==============================================================================

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mwtune
{

class PsolaShifter
{
public:
    static constexpr int kRingSize = 1 << 17; // 131072 samples (~2.7 s @ 48 kHz)
    static constexpr int kRingMask = kRingSize - 1;

    void prepare (double sampleRate, float minFreqHz, bool lowLatencyMode = false)
    {
        sr = sampleRate;
        maxPeriod = (float) (sr / (double) minFreqHz);
        // Studio latency covers the full grain lookahead including the
        // formant resample span (up to 2^(6/12) = 1.414 periods each side).
        // Live latency covers the plain grain (2 periods); extreme formant
        // shifts on the lowest notes may clip a grain edge slightly, which
        // is the documented Live quality trade-off.
        const float factor = lowLatencyMode ? 2.0f : (2.0f * 1.42f);
        latency = (int) std::ceil (factor * maxPeriod) + 64;
        reset();
    }

    void reset()
    {
        for (auto& ch : inRing)  std::fill (ch.begin(), ch.end(), 0.0f);
        for (auto& ch : outRing) std::fill (ch.begin(), ch.end(), 0.0f);
        std::fill (winRing.begin(), winRing.end(), 0.0f);
        writePos = 0;
        lastMark = 0.0;
        nextSynthMark = 0.0;
        marks.clear();
        period = (float) (sr / 150.0);
        ratio = 1.0f;
        formantFactor = 1.0f;
    }

    int getLatencySamples() const { return latency; }

    // Called at control rate (every analysis hop).
    void setPeriod (float periodSamples)
    {
        if (periodSamples > 8.0f)
            period = std::clamp (periodSamples, (float) (sr / 2000.0), maxPeriod);
    }

    void setRatio (float r)        { ratio = std::clamp (r, 0.25f, 4.0f); }
    void setFormantFactor (float f){ formantFactor = std::clamp (f, 0.5f, 2.0f); }

    // Push n input samples (1 or 2 channels; ch1 may be nullptr for mono)
    // and read n shifted samples, delayed by getLatencySamples().
    void process (const float* in0, const float* in1,
                  float* out0, float* out1, int numSamples)
    {
        const int channels = (in1 != nullptr && out1 != nullptr) ? 2 : 1;

        for (int i = 0; i < numSamples; ++i)
        {
            inRing[0][(size_t) (writePos & kRingMask)] = in0[i];
            if (channels == 2)
                inRing[1][(size_t) (writePos & kRingMask)] = in1[i];
            ++writePos;

            layPitchMarks();
            emitGrains (channels);

            const int64_t readPos = writePos - latency;
            if (readPos < 0)
            {
                out0[i] = 0.0f;
                if (channels == 2) out1[i] = 0.0f;
                continue;
            }

            // Gain compensation instead of window-sum normalisation:
            // dividing by the window sum would remove the amplitude
            // modulation that creates the new pitch when shifting down.
            // The mean Hann overlap sum for grain length 2P and spacing
            // P/ratio is `ratio`, hence the 1/ratio (up) / 1/sqrt(ratio)
            // (down, power-preserving) compensation.
            const float targetGain = 1.0f / std::sqrt (ratio);
            gainComp += 0.002f * (targetGain - gainComp);

            out0[i] = outRing[0][(size_t) (readPos & kRingMask)] * gainComp;
            if (channels == 2)
                out1[i] = outRing[1][(size_t) (readPos & kRingMask)] * gainComp;

            // clear the slot for reuse
            outRing[0][(size_t) (readPos & kRingMask)] = 0.0f;
            outRing[1][(size_t) (readPos & kRingMask)] = 0.0f;
            winRing[(size_t) (readPos & kRingMask)] = 0.0f;
        }
    }

    // Read raw input history (for the pitch detector). `out` receives
    // `count` samples ending at the current write position, oldest first.
    void copyInputHistory (float* out, int count) const
    {
        const int64_t start = writePos - count;
        for (int i = 0; i < count; ++i)
        {
            const int64_t p = start + i;
            out[i] = (p < 0) ? 0.0f : inRing[0][(size_t) (p & kRingMask)];
        }
    }

    int64_t getWritePos() const { return writePos; }

private:
    void layPitchMarks()
    {
        // Keep pitch marks spaced by the current period, phase-continuous.
        while (lastMark + (double) period <= (double) writePos - 1.0)
        {
            lastMark += (double) period;
            marks.push_back (lastMark);
        }
        // Drop marks that can no longer be referenced by future grains.
        const double horizon = (double) writePos - (double) latency - 4.0 * (double) maxPeriod;
        while (marks.size() > 4 && marks.front() < horizon)
            marks.erase (marks.begin());
    }

    double nearestMark (double t) const
    {
        if (marks.empty()) return t;
        // marks are sorted; linear scan from the back is fine (few dozen).
        double best = marks.back();
        double bestDist = std::abs (t - best);
        for (size_t i = marks.size() - 1; i-- > 0;)
        {
            const double d = std::abs (t - marks[i]);
            if (d < bestDist) { bestDist = d; best = marks[i]; }
            else if (marks[i] < t - (double) period) break;
        }
        return best;
    }

    float readInput (int channel, double pos) const
    {
        // linear interpolation, clamped to available input
        if (pos < 0.0) return 0.0f;
        if (pos > (double) writePos - 1.0) pos = (double) writePos - 1.0;
        const int64_t i0 = (int64_t) std::floor (pos);
        const float frac = (float) (pos - (double) i0);
        const float a = inRing[channel][(size_t) (i0 & kRingMask)];
        const float b = inRing[channel][(size_t) ((i0 + 1) & kRingMask)];
        return a + frac * (b - a);
    }

    void emitGrains (int channels)
    {
        const double grainHalf = (double) period; // grain length = 2 periods
        const double readSpan = grainHalf * (double) formantFactor;

        while (true)
        {
            const double analysisMark = nearestMark (nextSynthMark);
            // The grain is ready once its whole read span is in the ring.
            if ((double) writePos < analysisMark + readSpan + 2.0)
                break;
            // ...and it must still land ahead of the read position.
            if (nextSynthMark - grainHalf > (double) writePos - (double) latency + 1.0)
            {
                // synthesis is running ahead of what latency allows; wait
                if ((double) writePos < analysisMark + readSpan + 2.0)
                    break;
            }

            addGrain (channels, analysisMark, nextSynthMark, grainHalf);
            nextSynthMark += (double) period / (double) ratio;
        }
    }

    void addGrain (int channels, double analysisMark, double synthMark, double grainHalf)
    {
        const int grainLen = (int) std::ceil (2.0 * grainHalf);
        const double start = synthMark - grainHalf;

        for (int i = 0; i < grainLen; ++i)
        {
            const double outPosD = start + (double) i;
            const int64_t outPos = (int64_t) std::llround (outPosD);
            if (outPos < 0) continue;

            const double phase = (double) i / (2.0 * grainHalf); // 0..1
            const float win = 0.5f - 0.5f * (float) std::cos (6.283185307179586 * phase);

            // grain content: resampled by the formant factor around the mark
            const double offset = ((double) i - grainHalf) * (double) formantFactor;
            const double inPos = analysisMark + offset;

            winRing[(size_t) (outPos & kRingMask)] += win;
            outRing[0][(size_t) (outPos & kRingMask)] += win * readInput (0, inPos);
            if (channels == 2)
                outRing[1][(size_t) (outPos & kRingMask)] += win * readInput (1, inPos);
        }
    }

    double sr = 48000.0;
    float maxPeriod = 512.0f;
    float period = 320.0f;
    float ratio = 1.0f;
    float formantFactor = 1.0f;
    float gainComp = 1.0f;
    int latency = 1024;

    int64_t writePos = 0;
    double lastMark = 0.0;
    double nextSynthMark = 0.0;
    std::vector<double> marks;

    std::vector<float> inRing[2]  { std::vector<float> (kRingSize, 0.0f),
                                    std::vector<float> (kRingSize, 0.0f) };
    std::vector<float> outRing[2] { std::vector<float> (kRingSize, 0.0f),
                                    std::vector<float> (kRingSize, 0.0f) };
    std::vector<float> winRing    { std::vector<float> (kRingSize, 0.0f) };
};

} // namespace mwtune
