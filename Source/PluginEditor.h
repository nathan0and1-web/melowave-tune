//==============================================================================
// MeloWave Tune - editor (MeloWave colours, same LookAndFeel family as
// MeloWave Samples)
//==============================================================================

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace MeloWaveColours
{
inline const juce::Colour background { 0xff14161c };
inline const juce::Colour panel { 0xff1d2029 };
inline const juce::Colour panelLight { 0xff262a36 };
inline const juce::Colour accent { 0xff35c4d8 };
inline const juce::Colour accentWarm { 0xffff8a4c };
inline const juce::Colour text { 0xffe8eaf0 };
inline const juce::Colour textDim { 0xff9aa1b1 };
inline const juce::Colour good { 0xff4cd88a };
} // namespace MeloWaveColours

class MeloWaveLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MeloWaveLookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
};

// Live pitch display: detected note, target note, cents error, history curve.
class PitchDisplay : public juce::Component
{
public:
    void pushStatus (const mwtune::EngineStatus& s);
    void paint (juce::Graphics&) override;

private:
    struct Point { float midi; int target; bool voiced; };
    std::vector<Point> history;
    mwtune::EngineStatus last;
};

class MeloWaveTuneEditor : public juce::AudioProcessorEditor,
                           private juce::Timer,
                           private juce::ChangeListener
{
public:
    explicit MeloWaveTuneEditor (MeloWaveTuneProcessor&);
    ~MeloWaveTuneEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshLicenseUi();
    void setupSlider (juce::Slider&, juce::Label&, const juce::String& name);
    void setupCombo (juce::ComboBox&, juce::Label&, const juce::String& name,
                     const juce::StringArray& items);

    MeloWaveTuneProcessor& processor;
    MeloWaveLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    PitchDisplay pitchDisplay;

    juce::ComboBox presetBox, keyBox, scaleBox, voiceBox, modeBox;
    juce::Label presetLabel, keyLabel, scaleLabel, voiceLabel, modeLabel;

    juce::Slider retuneSlider, amountSlider, humanizeSlider, formantSlider,
        mixSlider, inputGainSlider, outputGainSlider;
    juce::Label retuneLabel, amountLabel, humanizeLabel, formantLabel,
        mixLabel, inputGainLabel, outputGainLabel;

    juce::ToggleButton bypassToggle { "Bypass" };

    // licence zone
    juce::Label licenseStatusLabel;
    juce::Label licenseErrorLabel;
    juce::TextEditor licenseKeyEditor;
    juce::TextButton activateButton { "Activer" };
    juce::TextButton buyButton;
    juce::Label latencyLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<ComboBoxAttachment> keyAttach, scaleAttach, voiceAttach, modeAttach;
    std::unique_ptr<SliderAttachment> retuneAttach, amountAttach, humanizeAttach,
        formantAttach, mixAttach, inputGainAttach, outputGainAttach;
    std::unique_ptr<ButtonAttachment> bypassAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeloWaveTuneEditor)
};
