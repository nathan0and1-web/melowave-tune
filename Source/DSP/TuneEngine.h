//==============================================================================
// MeloWave Tune - correction engine (original code)
//
// Pipeline, per analysis hop (64 samples):
//   YIN pitch estimate -> scale quantization (hysteresis) -> target shift in
//   semitones, scaled by Amount and relaxed by Humanize on sustained notes
//   -> one-pole smoothing with the Retune time constant -> TD-PSOLA shift.
// Unvoiced frames glide the shift back to 0 so consonants stay natural.
//==============================================================================

#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "PitchShifter.h"
#include "ScaleQuantizer.h"
#include "YinDetector.h"

namespace mwtune
{

enum class VoiceType { Soprano = 0, AltoTenor, Bass, Instrument, Count };
enum class EngineMode { Live = 0, Studio, Count };

inline void voiceRange (VoiceType v, float& minHz, float& maxHz)
{
    switch (v)
    {
        case VoiceType::Soprano:   minHz = 110.0f; maxHz = 1400.0f; break;
        case VoiceType::AltoTenor: minHz = 75.0f;  maxHz = 1000.0f; break;
        case VoiceType::Bass:      minHz = 65.0f;  maxHz = 600.0f;  break;
        case VoiceType::Instrument:minHz = 65.0f;  maxHz = 1600.0f; break;
        default:                   minHz = 75.0f;  maxHz = 1000.0f; break;
    }
}

struct EngineParams
{
    int keyRoot = 0;                       // 0 = C
    ScaleType scale = ScaleType::Major;
    VoiceType voice = VoiceType::AltoTenor;
    EngineMode mode = EngineMode::Studio;
    float retuneMs = 80.0f;                // 0..400 (0 = hard tune)
    float amount = 1.0f;                   // 0..1
    float humanize = 0.0f;                 // 0..1
    float formantSemitones = 0.0f;         // -6..+6
    float mix = 1.0f;                      // 0..1 wet
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    bool bypass = false;
};

struct EngineStatus
{
    float detectedMidi = -1.0f;   // fractional, -1 when unvoiced
    int targetMidi = -1;
    float centsOff = 0.0f;        // detected vs target, in cents
    float appliedShiftSt = 0.0f;  // current smoothed shift, semitones
    bool voiced = false;
    float confidence = 0.0f;
};

class TuneEngine
{
public:
    static constexpr int kHop = 64;

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        maxBlock = std::max (maxBlockSize, 64);
        configureForParams();
        reset();
    }

    void reset()
    {
        yin.reset();
        quantizer.reset();
        shifter.reset();
        hopCounter = 0;
        smoothedShiftSt = 0.0f;
        smoothedPeriod = (float) (sr / 150.0);
        stableNoteTime = 0.0f;
        lastTarget = -1;
        status = {};
        dryDelay.assign ((size_t) (latency + maxBlock + 64), 0.0f);
        dryWrite = 0;
    }

    void setParams (const EngineParams& p)
    {
        const bool structuralChange =
            p.voice != params.voice || p.mode != params.mode;
        params = p;
        quantizer.setKey (params.keyRoot);
        quantizer.setScale (params.scale);
        if (structuralChange && sr > 0.0)
            configureForParams();
    }

    int getLatencySamples() const { return latency; }
    const EngineStatus& getStatus() const { return status; }

    // Mono or stereo (in1/out1 may be nullptr). Buffers are processed in place
    // semantics: outputs may alias inputs channel-wise.
    void process (const float* in0, const float* in1,
                  float* out0, float* out1, int numSamples)
    {
        const float inGain = std::pow (10.0f, params.inputGainDb / 20.0f);
        const float outGain = std::pow (10.0f, params.outputGainDb / 20.0f);

        scratch0.resize ((size_t) numSamples);
        scratch1.resize ((size_t) numSamples);
        wet0.resize ((size_t) numSamples);
        wet1.resize ((size_t) numSamples);

        for (int i = 0; i < numSamples; ++i)
        {
            scratch0[(size_t) i] = in0[i] * inGain;
            scratch1[(size_t) i] = (in1 != nullptr ? in1[i] : in0[i]) * inGain;
        }

        // Control-rate updates run on a fixed hop grid, independent of the
        // host block size, so behaviour is identical in every DAW.
        int done = 0;
        while (done < numSamples)
        {
            const int chunk = std::min (numSamples - done, kHop - hopCounter);
            shifter.process (scratch0.data() + done,
                             in1 != nullptr ? scratch1.data() + done : nullptr,
                             wet0.data() + done,
                             in1 != nullptr ? wet1.data() + done : nullptr,
                             chunk);
            done += chunk;
            hopCounter += chunk;
            if (hopCounter >= kHop)
            {
                hopCounter = 0;
                controlUpdate();
            }
        }

        // Mix with the dry signal delayed by the same latency (phase-aligned).
        const float wetMix = params.bypass ? 0.0f : params.mix;
        const int drySize = (int) dryDelay.size();
        for (int i = 0; i < numSamples; ++i)
        {
            dryDelay[(size_t) dryWrite] = scratch0[(size_t) i];
            const int readIdx = (dryWrite - latency + drySize * 2) % drySize;
            const float dry0 = dryDelay[(size_t) readIdx];
            dryWrite = (dryWrite + 1) % drySize;

            out0[i] = (dry0 * (1.0f - wetMix) + wet0[(size_t) i] * wetMix) * outGain;
            if (out1 != nullptr)
            {
                // second dry channel: reuse the same delay line shape by
                // delaying via the shifter input history is overkill; the wet
                // path dominates stereo vocals, and the dry tap uses ch0's
                // delay length on ch1's own ring below.
                out1[i] = wet1[(size_t) i] * wetMix * outGain
                          + dryTap1 (scratch1[(size_t) i]) * (1.0f - wetMix) * outGain;
            }
        }
    }

private:
    void configureForParams()
    {
        float minHz, maxHz;
        voiceRange (params.voice, minHz, maxHz);

        const bool live = params.mode == EngineMode::Live;
        // Live: shorter YIN window + lighter median -> faster reaction.
        // Studio: longer window + stronger median -> steadier estimate.
        const int yinWindow = live ? 1024 : 2048;
        yin.prepare (sr, minHz, maxHz, yinWindow);
        yin.setMedianLength (live ? 3 : 5);
        yinHistory.assign ((size_t) yin.getRequiredHistory(), 0.0f);

        shifter.prepare (sr, minHz, live);
        latency = shifter.getLatencySamples();
        dryDelay.assign ((size_t) (latency + maxBlock + 64), 0.0f);
        dryDelay1.assign ((size_t) (latency + maxBlock + 64), 0.0f);
        dryWrite = 0;
        dryWrite1 = 0;
    }

    float dryTap1 (float input)
    {
        const int size = (int) dryDelay1.size();
        if (size == 0) return input;
        dryDelay1[(size_t) dryWrite1] = input;
        const int readIdx = (dryWrite1 - latency + size * 2) % size;
        const float v = dryDelay1[(size_t) readIdx];
        dryWrite1 = (dryWrite1 + 1) % size;
        return v;
    }

    void controlUpdate()
    {
        shifter.copyInputHistory (yinHistory.data(), (int) yinHistory.size());
        const PitchEstimate est = yin.analyse (yinHistory.data());

        const float hopSeconds = (float) kHop / (float) sr;
        float desiredShiftSt = 0.0f;

        if (est.voiced)
        {
            const float midi = freqToMidi (est.frequencyHz);
            const int target = quantizer.quantize (midi);

            // Humanize: the longer a note is held steadily, the more the
            // correction relaxes so vibrato and natural drift survive.
            if (target == lastTarget)
                stableNoteTime += hopSeconds;
            else
            {
                stableNoteTime = 0.0f;
                lastTarget = target;
            }
            const float sustain = std::clamp ((stableNoteTime - 0.25f) / 0.8f, 0.0f, 1.0f);
            const float humanizeRelax = 1.0f - 0.75f * params.humanize * sustain;

            desiredShiftSt = ((float) target - midi) * params.amount * humanizeRelax;
            desiredShiftSt = std::clamp (desiredShiftSt, -12.0f, 12.0f);

            const float targetPeriod = (float) (sr / (double) est.frequencyHz);
            smoothedPeriod += 0.35f * (targetPeriod - smoothedPeriod);

            status.detectedMidi = midi;
            status.targetMidi = target;
            status.centsOff = (midi - (float) target) * 100.0f;
            status.voiced = true;
            status.confidence = est.confidence;
        }
        else
        {
            stableNoteTime = 0.0f;
            lastTarget = -1;
            status.detectedMidi = -1.0f;
            status.targetMidi = -1;
            status.centsOff = 0.0f;
            status.voiced = false;
            status.confidence = 0.0f;
            desiredShiftSt = 0.0f;
        }

        // Retune smoothing: one-pole with time constant = retuneMs.
        // 0 ms snaps instantly (hard-tune); unvoiced frames glide back to 0
        // with a fixed gentle constant so consonants are not pitch-bent.
        float coeff;
        if (! est.voiced)
            coeff = std::exp (-hopSeconds / 0.060f);
        else if (params.retuneMs <= 0.5f)
            coeff = 0.0f;
        else
            coeff = std::exp (-hopSeconds / (params.retuneMs * 0.001f));

        smoothedShiftSt = coeff * smoothedShiftSt + (1.0f - coeff) * desiredShiftSt;
        status.appliedShiftSt = smoothedShiftSt;

        shifter.setPeriod (smoothedPeriod);
        shifter.setRatio (std::pow (2.0f, smoothedShiftSt / 12.0f));
        shifter.setFormantFactor (std::pow (2.0f, params.formantSemitones / 12.0f));
    }

    double sr = 48000.0;
    int maxBlock = 512;
    int latency = 0;
    int hopCounter = 0;

    EngineParams params;
    YinDetector yin;
    ScaleQuantizer quantizer;
    PsolaShifter shifter;
    EngineStatus status;

    std::vector<float> yinHistory;
    std::vector<float> scratch0, scratch1, wet0, wet1;
    std::vector<float> dryDelay, dryDelay1;
    int dryWrite = 0;
    int dryWrite1 = 0;

    float smoothedShiftSt = 0.0f;
    float smoothedPeriod = 320.0f;
    float stableNoteTime = 0.0f;
    int lastTarget = -1;
};

} // namespace mwtune
