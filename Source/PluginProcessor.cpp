//==============================================================================
// MeloWave Tune - processor implementation
//==============================================================================

#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mwtune;

namespace
{
const juce::StringArray kKeyNames {
    "Do (C)", "Do# (C#)", "R\xc3\xa9 (D)", "R\xc3\xa9# (D#)", "Mi (E)", "Fa (F)",
    "Fa# (F#)", "Sol (G)", "Sol# (G#)", "La (A)", "La# (A#)", "Si (B)"
};
const juce::StringArray kScaleNames {
    "Majeure", "Mineure naturelle", "Mineure harmonique",
    "Pentatonique majeure", "Pentatonique mineure", "Blues",
    "Dorien", "Mixolydien", "Chromatique"
};
const juce::StringArray kVoiceNames {
    "Soprano", "Alto / T\xc3\xa9nor", "Basse", "Instrument"
};
const juce::StringArray kModeNames { "Live (faible latence)", "Studio (qualit\xc3\xa9)" };
} // namespace

MeloWaveTuneProcessor::MeloWaveTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MeloWaveTuneState", createParameterLayout())
{
    license.reverifyIfNeeded();
}

MeloWaveTuneProcessor::~MeloWaveTuneProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout MeloWaveTuneProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "key", 1 }, "Tonalit\xc3\xa9", kKeyNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "scale", 1 }, "Gamme", kScaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "voice", 1 }, "Type de voix", kVoiceNames, 1));
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "mode", 1 }, "Mode", kModeNames, 1));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "retune", 1 }, "Retune Speed",
        NormalisableRange<float> (0.0f, 400.0f, 1.0f, 0.45f), 60.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "amount", 1 }, "Amount",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "humanize", 1 }, "Humanize",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "formant", 1 }, "Formant",
        NormalisableRange<float> (-6.0f, 6.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("st")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "inputGain", 1 }, "Gain entr\xc3\xa9" "e",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "outputGain", 1 }, "Gain sortie",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "bypass", 1 }, "Bypass", false));

    return layout;
}

EngineParams MeloWaveTuneProcessor::readParams() const
{
    EngineParams p;
    p.keyRoot = (int) apvts.getRawParameterValue ("key")->load();
    p.scale = (ScaleType) (int) apvts.getRawParameterValue ("scale")->load();
    p.voice = (VoiceType) (int) apvts.getRawParameterValue ("voice")->load();
    p.mode = (EngineMode) (int) apvts.getRawParameterValue ("mode")->load();
    p.retuneMs = apvts.getRawParameterValue ("retune")->load();
    p.amount = apvts.getRawParameterValue ("amount")->load() / 100.0f;
    p.humanize = apvts.getRawParameterValue ("humanize")->load() / 100.0f;
    p.formantSemitones = apvts.getRawParameterValue ("formant")->load();
    p.mix = apvts.getRawParameterValue ("mix")->load() / 100.0f;
    p.inputGainDb = apvts.getRawParameterValue ("inputGain")->load();
    p.outputGainDb = apvts.getRawParameterValue ("outputGain")->load();
    p.bypass = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    return p;
}

void MeloWaveTuneProcessor::applyPreset (int index)
{
    if (index < 0 || index >= kNumPresets) return;
    currentPreset = index;
    const Preset& pr = kPresets[index];
    auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    set ("retune", pr.retuneMs);
    set ("amount", pr.amountPct);
    set ("humanize", pr.humanizePct);
    set ("formant", pr.formantSt);
    set ("mix", pr.mixPct);
    set ("mode", (float) pr.mode);
}

void MeloWaveTuneProcessor::setCurrentProgram (int index) { applyPreset (index); }

const juce::String MeloWaveTuneProcessor::getProgramName (int index)
{
    if (index >= 0 && index < kNumPresets)
        return kPresets[index].name;
    return {};
}

void MeloWaveTuneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (readParams());
    lastReportedLatency = engine.getLatencySamples();
    setLatencySamples (lastReportedLatency);
    dropoutPhase = 0.0;
}

void MeloWaveTuneProcessor::releaseResources() {}

bool MeloWaveTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
           && in == out;
}

void MeloWaveTuneProcessor::applyTrialDropouts (juce::AudioBuffer<float>& buffer)
{
    // After the trial: 0.4 s of silence every 12 s until activation.
    const int n = buffer.getNumSamples();
    const double period = 12.0 * currentSampleRate;
    const double muteLen = 0.4 * currentSampleRate;
    for (int i = 0; i < n; ++i)
    {
        if (dropoutPhase < muteLen)
        {
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, 0.0f);
        }
        dropoutPhase += 1.0;
        if (dropoutPhase >= period)
            dropoutPhase -= period;
    }
}

void MeloWaveTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    engine.setParams (readParams());
    const int latency = engine.getLatencySamples();
    if (latency != lastReportedLatency)
    {
        lastReportedLatency = latency;
        setLatencySamples (latency);
    }

    const int numChannels = buffer.getNumChannels();
    const int n = buffer.getNumSamples();
    if (numChannels == 1)
    {
        engine.process (buffer.getReadPointer (0), nullptr,
                        buffer.getWritePointer (0), nullptr, n);
    }
    else if (numChannels >= 2)
    {
        // engine reads inputs before writing outputs channel-wise; use
        // temporary copies because PSOLA reads history from its own rings,
        // but the input pointers must stay valid during the call.
        engine.process (buffer.getReadPointer (0), buffer.getReadPointer (1),
                        buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    }

    if (license.getState() == LicenseState::TrialExpired)
        applyTrialDropouts (buffer);
}

juce::AudioProcessorEditor* MeloWaveTuneProcessor::createEditor()
{
    return new MeloWaveTuneEditor (*this);
}

void MeloWaveTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("currentPreset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MeloWaveTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        currentPreset = (int) state.getProperty ("currentPreset", 1);
        apvts.replaceState (state);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MeloWaveTuneProcessor();
}
