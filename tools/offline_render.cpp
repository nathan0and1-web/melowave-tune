//==============================================================================
// MeloWave Tune - offline demo renderer.
// Reads a 16-bit mono WAV, runs it through the TuneEngine (C major, Studio,
// Retune 40 ms, Amount 100 %) and writes the corrected WAV.
//   g++ -std=c++17 -O2 -I Source tools/offline_render.cpp -o offline_render
//   ./offline_render demo/demo_before.wav demo/demo_after.wav
//==============================================================================

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "DSP/TuneEngine.h"

using namespace mwtune;

static bool readWav16 (const char* path, std::vector<float>& out, int& sampleRate)
{
    FILE* f = std::fopen (path, "rb");
    if (! f) return false;
    char riff[4];
    if (std::fread (riff, 1, 4, f) != 4 || std::memcmp (riff, "RIFF", 4) != 0) { std::fclose (f); return false; }
    std::fseek (f, 4, SEEK_CUR);
    char waveTag[4];
    if (std::fread (waveTag, 1, 4, f) != 4) { std::fclose (f); return false; }

    sampleRate = 48000;
    bool ok = false;
    while (true)
    {
        char id[4];
        uint32_t size = 0;
        if (std::fread (id, 1, 4, f) != 4) break;
        if (std::fread (&size, 4, 1, f) != 1) break;
        if (std::memcmp (id, "fmt ", 4) == 0)
        {
            std::fseek (f, 4, SEEK_CUR); // audio format + channels
            uint32_t sr = 0;
            std::fread (&sr, 4, 1, f);
            sampleRate = (int) sr;
            std::fseek (f, (long) size - 8, SEEK_CUR);
        }
        else if (std::memcmp (id, "data", 4) == 0)
        {
            const int n = (int) (size / 2);
            out.resize ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                int16_t v = 0;
                std::fread (&v, 2, 1, f);
                out[(size_t) i] = (float) v / 32768.0f;
            }
            ok = true;
            break;
        }
        else
        {
            std::fseek (f, (long) size + (size & 1), SEEK_CUR);
        }
    }
    std::fclose (f);
    return ok;
}

static bool writeWav16 (const char* path, const std::vector<float>& in, int sampleRate)
{
    FILE* f = std::fopen (path, "wb");
    if (! f) return false;
    const uint32_t dataSize = (uint32_t) (in.size() * 2);
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + dataSize);
    std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f); w32 (16); w16 (1); w16 (1);
    w32 ((uint32_t) sampleRate); w32 ((uint32_t) sampleRate * 2); w16 (2); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (dataSize);
    for (float s : in)
    {
        const float c = std::max (-1.0f, std::min (1.0f, s));
        const int16_t v = (int16_t) (c * 32767.0f);
        std::fwrite (&v, 2, 1, f);
    }
    std::fclose (f);
    return true;
}

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf ("usage: offline_render <in.wav> <out.wav> [retuneMs]\n");
        return 1;
    }
    std::vector<float> in;
    int sr = 48000;
    if (! readWav16 (argv[1], in, sr))
    {
        std::printf ("cannot read %s\n", argv[1]);
        return 1;
    }

    TuneEngine engine;
    engine.prepare (sr, 512);
    EngineParams p;
    p.keyRoot = 0; // C
    p.scale = ScaleType::Major;
    p.voice = VoiceType::AltoTenor;
    p.mode = EngineMode::Studio;
    p.retuneMs = (argc > 3) ? (float) std::atof (argv[3]) : 40.0f;
    p.amount = 1.0f;
    p.humanize = 0.0f;
    p.mix = 1.0f;
    engine.setParams (p);

    std::vector<float> out (in.size(), 0.0f);
    for (size_t off = 0; off < in.size(); off += 512)
    {
        const int chunk = (int) std::min<size_t> (512, in.size() - off);
        engine.process (in.data() + off, nullptr, out.data() + off, nullptr, chunk);
    }

    if (! writeWav16 (argv[2], out, sr))
    {
        std::printf ("cannot write %s\n", argv[2]);
        return 1;
    }
    std::printf ("rendered %zu samples @ %d Hz, latency %d samples (%.1f ms)\n",
                 in.size(), sr, engine.getLatencySamples(),
                 1000.0 * engine.getLatencySamples() / sr);
    return 0;
}
