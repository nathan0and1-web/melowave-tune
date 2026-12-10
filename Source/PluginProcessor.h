//==============================================================================
// MeloWave Tune - vocal pitch correction plugin (MeloWave Studio)
//==============================================================================

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/TuneEngine.h"
#include "LicenseManager.h"

namespace mwtune
{

struct Preset
{
    const char* name;
    float retuneMs;
    float amountPct;
    float humanizePct;
    float formantSt;
    float mixPct;
    int mode; // 0 Live, 1 Studio
};

inline const Preset kPresets[] = {
    { "Naturel",       120.0f,  85.0f, 60.0f, 0.0f, 100.0f, 1 },
    { "Pop",            60.0f, 100.0f, 25.0f, 0.0f, 100.0f, 1 },
    { "Hard Tune Rap",   0.0f, 100.0f,  0.0f, 0.0f, 100.0f, 1 },
    { "Live",           40.0f,  90.0f, 20.0f, 0.0f, 100.0f, 0 },
    { "Robot",           0.0f, 100.0f,  0.0f, 0.0f, 100.0f, 1 },
    { "Doux",          220.0f,  55.0f, 80.0f, 0.0f,  85.0f, 1 },
};
inline constexpr int kNumPresets = 6;

} // namespace mwtune

class MeloWaveTuneProcessor : public juce::AudioProcessor
{
public:
    MeloWaveTuneProcessor();
    ~MeloWaveTuneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MeloWave Tune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return mwtune::kNumPresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    mwtune::LicenseManager license;

    mwtune::EngineStatus getEngineStatus() const { return engine.getStatus(); }
    int getEngineLatencySamples() const { return engine.getLatencySamples(); }
    void applyPreset (int index);

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    mwtune::EngineParams readParams() const;
    void applyTrialDropouts (juce::AudioBuffer<float>& buffer);

    mwtune::TuneEngine engine;
    int currentPreset = 1; // Pop
    int lastReportedLatency = -1;

    // trial-expired dropouts: 0.4 s of silence every 12 s
    double dropoutPhase = 0.0;
    double currentSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeloWaveTuneProcessor)
};
