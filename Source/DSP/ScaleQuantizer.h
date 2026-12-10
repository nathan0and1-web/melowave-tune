//==============================================================================
// MeloWave Tune - scale quantizer with anti-bounce hysteresis (original code)
//==============================================================================

#pragma once

#include <algorithm>
#include <cmath>

namespace mwtune
{

enum class ScaleType
{
    Major = 0,
    NaturalMinor,
    HarmonicMinor,
    MajorPentatonic,
    MinorPentatonic,
    Blues,
    Dorian,
    Mixolydian,
    Chromatic,
    Count
};

inline const char* scaleName (ScaleType s)
{
    switch (s)
    {
        case ScaleType::Major:           return "Majeure";
        case ScaleType::NaturalMinor:    return "Mineure naturelle";
        case ScaleType::HarmonicMinor:   return "Mineure harmonique";
        case ScaleType::MajorPentatonic: return "Pentatonique majeure";
        case ScaleType::MinorPentatonic: return "Pentatonique mineure";
        case ScaleType::Blues:           return "Blues";
        case ScaleType::Dorian:          return "Dorien";
        case ScaleType::Mixolydian:      return "Mixolydien";
        case ScaleType::Chromatic:       return "Chromatique";
        default:                         return "";
    }
}

// Semitone sets relative to the root, one octave.
inline int scaleSemitones (ScaleType s, int* out, int maxOut)
{
    static const int major[]    = { 0, 2, 4, 5, 7, 9, 11 };
    static const int natMinor[] = { 0, 2, 3, 5, 7, 8, 10 };
    static const int harmMinor[]= { 0, 2, 3, 5, 7, 8, 11 };
    static const int majPent[]  = { 0, 2, 4, 7, 9 };
    static const int minPent[]  = { 0, 3, 5, 7, 10 };
    static const int blues[]    = { 0, 3, 5, 6, 7, 10 };
    static const int dorian[]   = { 0, 2, 3, 5, 7, 9, 10 };
    static const int mixo[]     = { 0, 2, 4, 5, 7, 9, 10 };
    static const int chroma[]   = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

    const int* src = major;
    int n = 7;
    switch (s)
    {
        case ScaleType::Major:           src = major;     n = 7;  break;
        case ScaleType::NaturalMinor:    src = natMinor;  n = 7;  break;
        case ScaleType::HarmonicMinor:   src = harmMinor; n = 7;  break;
        case ScaleType::MajorPentatonic: src = majPent;   n = 5;  break;
        case ScaleType::MinorPentatonic: src = minPent;   n = 5;  break;
        case ScaleType::Blues:           src = blues;     n = 6;  break;
        case ScaleType::Dorian:          src = dorian;    n = 7;  break;
        case ScaleType::Mixolydian:      src = mixo;      n = 7;  break;
        case ScaleType::Chromatic:       src = chroma;    n = 12; break;
        default: break;
    }
    n = std::min (n, maxOut);
    for (int i = 0; i < n; ++i) out[i] = src[i];
    return n;
}

inline float freqToMidi (float freqHz)
{
    return 69.0f + 12.0f * std::log2 (std::max (freqHz, 1.0f) / 440.0f);
}

inline float midiToFreq (float midi)
{
    return 440.0f * std::pow (2.0f, (midi - 69.0f) / 12.0f);
}

class ScaleQuantizer
{
public:
    void setKey (int rootPitchClass)          // 0 = C ... 11 = B
    {
        root = ((rootPitchClass % 12) + 12) % 12;
    }

    void setScale (ScaleType s) { scale = s; }

    void reset() { currentTarget = -1; }

    bool isInScale (int midiNote) const
    {
        int semis[12];
        const int n = scaleSemitones (scale, semis, 12);
        const int pc = ((midiNote - root) % 12 + 12) % 12;
        for (int i = 0; i < n; ++i)
            if (semis[i] == pc) return true;
        return false;
    }

    // Nearest scale note to a fractional MIDI pitch (no hysteresis).
    int nearestScaleNote (float midiFloat) const
    {
        int best = (int) std::lround (midiFloat);
        float bestDist = 1.0e9f;
        const int centre = (int) std::lround (midiFloat);
        for (int cand = centre - 12; cand <= centre + 12; ++cand)
        {
            if (! isInScale (cand)) continue;
            const float d = std::abs (midiFloat - (float) cand);
            if (d < bestDist)
            {
                bestDist = d;
                best = cand;
            }
        }
        return best;
    }

    // Quantize with hysteresis: the target only changes when the new note is
    // clearly closer than the current one, which prevents rapid flip-flopping
    // when the sung pitch sits between two scale notes.
    int quantize (float midiFloat)
    {
        const int nearest = nearestScaleNote (midiFloat);

        if (currentTarget < 0 || ! isInScale (currentTarget))
        {
            currentTarget = nearest;
            return currentTarget;
        }

        if (nearest != currentTarget)
        {
            const float distNew = std::abs (midiFloat - (float) nearest);
            const float distCur = std::abs (midiFloat - (float) currentTarget);
            if (distNew < distCur - hysteresisSemitones)
                currentTarget = nearest;
        }
        return currentTarget;
    }

    int getCurrentTarget() const { return currentTarget; }
    void setHysteresis (float semitones) { hysteresisSemitones = std::clamp (semitones, 0.0f, 0.9f); }

private:
    int root = 0;
    ScaleType scale = ScaleType::Major;
    int currentTarget = -1;
    float hysteresisSemitones = 0.25f;
};

} // namespace mwtune
