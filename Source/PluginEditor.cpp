//==============================================================================
// MeloWave Tune - editor implementation
//==============================================================================

#include "PluginEditor.h"
#include "LicenseConfig.h"

using namespace MeloWaveColours;
using namespace mwtune;

//==============================================================================
MeloWaveLookAndFeel::MeloWaveLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panel);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, panelLight);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, panelLight);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, panelLight);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, background);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ToggleButton::tickDisabledColourId, textDim);
    setColour (juce::Slider::backgroundColourId, panelLight);
    setColour (juce::Slider::trackColourId, accent);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, panel);
    setColour (juce::Slider::textBoxOutlineColourId, panelLight);
}

void MeloWaveLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                const juce::Colour& backgroundColour,
                                                bool shouldDrawButtonAsHighlighted,
                                                bool shouldDrawButtonAsDown)
{
    auto colour = backgroundColour;
    if (shouldDrawButtonAsDown)
        colour = colour.brighter (0.25f);
    else if (shouldDrawButtonAsHighlighted)
        colour = colour.brighter (0.12f);

    auto bounds = button.getLocalBounds().toFloat();
    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (panelLight.brighter (0.15f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
}

void MeloWaveLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                        int buttonX, int buttonY, int buttonW, int buttonH,
                                        juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float> (0, 0, (float) width, (float) height);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) buttonX + (float) buttonW * 0.5f;
    const float cy = (float) buttonY + (float) buttonH * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

//==============================================================================
namespace
{
juce::String noteName (int midi)
{
    static const char* names[] = { "Do", "Do#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "Fa",
                                   "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    if (midi < 0) return "--";
    return juce::String (names[midi % 12]) + juce::String (midi / 12 - 1);
}
} // namespace

void PitchDisplay::pushStatus (const EngineStatus& s)
{
    last = s;
    history.push_back ({ s.detectedMidi, s.targetMidi, s.voiced });
    if (history.size() > 240)
        history.erase (history.begin(), history.begin() + (history.size() - 240));
    repaint();
}

void PitchDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (panelLight);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    auto curveArea = bounds.reduced (10.0f);
    curveArea.removeFromBottom (34.0f);

    // pitch history curve, mapped over a 3-octave window centred on the target
    if (! history.empty())
    {
        float centre = 69.0f;
        for (auto it = history.rbegin(); it != history.rend(); ++it)
            if (it->voiced) { centre = (float) it->target; break; }

        const float lo = centre - 18.0f, hi = centre + 18.0f;
        auto yFor = [&] (float midi)
        {
            return curveArea.getBottom()
                   - (midi - lo) / (hi - lo) * curveArea.getHeight();
        };

        // scale grid lines (octaves + centre target)
        g.setColour (panelLight);
        for (float m = std::ceil (lo); m <= hi; m += 12.0f)
            g.drawHorizontalLine ((int) yFor (m), curveArea.getX(), curveArea.getRight());

        juce::Path curve;
        bool started = false;
        const float stepX = curveArea.getWidth() / 240.0f;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto& p = history[i];
            const float x = curveArea.getX() + stepX * (float) i;
            if (! p.voiced)
            {
                started = false;
                continue;
            }
            const float y = yFor (juce::jlimit (lo, hi, p.midi));
            if (! started) { curve.startNewSubPath (x, y); started = true; }
            else curve.lineTo (x, y);
        }
        g.setColour (accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        // target line
        if (last.voiced)
        {
            g.setColour (accentWarm.withAlpha (0.8f));
            const float ty = yFor ((float) last.targetMidi);
            g.drawHorizontalLine ((int) ty, curveArea.getX(), curveArea.getRight());
        }
    }

    // textual readout
    auto textArea = bounds.reduced (10.0f);
    textArea.removeFromTop (textArea.getHeight() - 34.0f);

    g.setFont (juce::Font (juce::FontOptions (20.0f)).boldened());
    if (last.voiced)
    {
        const int detectedNote = (int) std::lround (last.detectedMidi);
        g.setColour (text);
        g.drawText (noteName (detectedNote), textArea.removeFromLeft (90), juce::Justification::centredLeft);

        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.setColour (accentWarm);
        g.drawText ("-> " + noteName (last.targetMidi),
                    textArea.removeFromLeft (110), juce::Justification::centredLeft);

        const float absCents = std::abs (last.centsOff);
        g.setColour (absCents < 10.0f ? good : (absCents < 25.0f ? accent : accentWarm));
        g.drawText (juce::String (last.centsOff >= 0 ? "+" : "")
                        + juce::String ((int) std::lround (last.centsOff)) + " cents",
                    textArea, juce::Justification::centredRight);
    }
    else
    {
        g.setColour (textDim);
        g.setFont (juce::Font (juce::FontOptions (15.0f)));
        g.drawText ("Chantez dans le micro...", textArea, juce::Justification::centredLeft);
    }
}

//==============================================================================
MeloWaveTuneEditor::MeloWaveTuneEditor (MeloWaveTuneProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (780, 560);

    titleLabel.setText ("MeloWave Tune", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (26.0f)).boldened());
    titleLabel.setColour (juce::Label::textColourId, accent);
    addAndMakeVisible (titleLabel);

    addAndMakeVisible (pitchDisplay);

    juce::StringArray presetNames;
    for (int i = 0; i < kNumPresets; ++i)
        presetNames.add (kPresets[i].name);
    setupCombo (presetBox, presetLabel, "Preset", presetNames);
    presetBox.setSelectedItemIndex (processor.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        processor.applyPreset (presetBox.getSelectedItemIndex());
    };

    setupCombo (keyBox, keyLabel, "Tonalit\xc3\xa9",
                { "Do (C)", "Do# (C#)", "R\xc3\xa9 (D)", "R\xc3\xa9# (D#)", "Mi (E)", "Fa (F)",
                  "Fa# (F#)", "Sol (G)", "Sol# (G#)", "La (A)", "La# (A#)", "Si (B)" });
    setupCombo (scaleBox, scaleLabel, "Gamme",
                { "Majeure", "Mineure naturelle", "Mineure harmonique",
                  "Pentatonique majeure", "Pentatonique mineure", "Blues",
                  "Dorien", "Mixolydien", "Chromatique" });
    setupCombo (voiceBox, voiceLabel, "Voix",
                { "Soprano", "Alto / T\xc3\xa9nor", "Basse", "Instrument" });
    setupCombo (modeBox, modeLabel, "Mode",
                { "Live (faible latence)", "Studio (qualit\xc3\xa9)" });

    setupSlider (retuneSlider, retuneLabel, "Retune (ms)");
    setupSlider (amountSlider, amountLabel, "Amount (%)");
    setupSlider (humanizeSlider, humanizeLabel, "Humanize (%)");
    setupSlider (formantSlider, formantLabel, "Formant (st)");
    setupSlider (mixSlider, mixLabel, "Mix (%)");
    setupSlider (inputGainSlider, inputGainLabel, "Entr\xc3\xa9" "e (dB)");
    setupSlider (outputGainSlider, outputGainLabel, "Sortie (dB)");

    addAndMakeVisible (bypassToggle);

    // licence zone
    licenseStatusLabel.setColour (juce::Label::textColourId, accentWarm);
    licenseStatusLabel.setFont (juce::Font (juce::FontOptions (14.0f)).boldened());
    addAndMakeVisible (licenseStatusLabel);

    licenseErrorLabel.setColour (juce::Label::textColourId, accentWarm);
    licenseErrorLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (licenseErrorLabel);

    licenseKeyEditor.setTextToShowWhenEmpty ("Cl\xc3\xa9 de licence (MWT2....)", textDim);
    addAndMakeVisible (licenseKeyEditor);

    addAndMakeVisible (activateButton);
    activateButton.onClick = [this]
    {
        processor.license.activateWithKey (licenseKeyEditor.getText());
        refreshLicenseUi();
    };
    licenseKeyEditor.onReturnKey = [this] { activateButton.triggerClick(); };

    buyButton.setButtonText (juce::String ("Acheter sur Payhip (")
                             + licenseconfig::PRICE_LABEL + ")");
    addAndMakeVisible (buyButton);
    buyButton.onClick = [this]
    {
        const juce::String url (licenseconfig::PAYHIP_PRODUCT_URL);
        if (url.isNotEmpty() && ! url.contains ("TODO"))
        {
            juce::URL (url).launchInDefaultBrowser();
        }
        else
        {
            licenseErrorLabel.setText (
                "La page d'achat Payhip n'est pas encore en ligne. "
                "L'essai gratuit de 14 jours est d\xc3\xa9j\xc3\xa0 actif.",
                juce::dontSendNotification);
        }
    };

    latencyLabel.setColour (juce::Label::textColourId, textDim);
    latencyLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (latencyLabel);

    auto& apvts = processor.apvts;
    keyAttach = std::make_unique<ComboBoxAttachment> (apvts, "key", keyBox);
    scaleAttach = std::make_unique<ComboBoxAttachment> (apvts, "scale", scaleBox);
    voiceAttach = std::make_unique<ComboBoxAttachment> (apvts, "voice", voiceBox);
    modeAttach = std::make_unique<ComboBoxAttachment> (apvts, "mode", modeBox);
    retuneAttach = std::make_unique<SliderAttachment> (apvts, "retune", retuneSlider);
    amountAttach = std::make_unique<SliderAttachment> (apvts, "amount", amountSlider);
    humanizeAttach = std::make_unique<SliderAttachment> (apvts, "humanize", humanizeSlider);
    formantAttach = std::make_unique<SliderAttachment> (apvts, "formant", formantSlider);
    mixAttach = std::make_unique<SliderAttachment> (apvts, "mix", mixSlider);
    inputGainAttach = std::make_unique<SliderAttachment> (apvts, "inputGain", inputGainSlider);
    outputGainAttach = std::make_unique<SliderAttachment> (apvts, "outputGain", outputGainSlider);
    bypassAttach = std::make_unique<ButtonAttachment> (apvts, "bypass", bypassToggle);

    processor.license.addChangeListener (this);
    refreshLicenseUi();
    startTimerHz (30);
}

MeloWaveTuneEditor::~MeloWaveTuneEditor()
{
    processor.license.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void MeloWaveTuneEditor::setupSlider (juce::Slider& slider, juce::Label& label, const juce::String& name)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    addAndMakeVisible (slider);
    label.setText (name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, textDim);
    label.setFont (juce::Font (juce::FontOptions (12.5f)));
    addAndMakeVisible (label);
}

void MeloWaveTuneEditor::setupCombo (juce::ComboBox& box, juce::Label& label,
                                     const juce::String& name, const juce::StringArray& items)
{
    box.addItemList (items, 1);
    addAndMakeVisible (box);
    label.setText (name, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, textDim);
    label.setFont (juce::Font (juce::FontOptions (12.5f)));
    addAndMakeVisible (label);
}

void MeloWaveTuneEditor::refreshLicenseUi()
{
    licenseStatusLabel.setText (processor.license.getStatusMessage(), juce::dontSendNotification);
    licenseErrorLabel.setText (processor.license.getLastError(), juce::dontSendNotification);

    const bool activated = processor.license.getState() == LicenseState::Activated;
    licenseKeyEditor.setVisible (! activated);
    activateButton.setVisible (! activated);
    buyButton.setVisible (! activated);
}

void MeloWaveTuneEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshLicenseUi();
}

void MeloWaveTuneEditor::timerCallback()
{
    pitchDisplay.pushStatus (processor.getEngineStatus());

    const int latency = processor.getEngineLatencySamples();
    const double sr = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.0;
    latencyLabel.setText ("Latence : " + juce::String (latency) + " samples ("
                              + juce::String (1000.0 * latency / sr, 1) + " ms), compens\xc3\xa9" "e par le DAW",
                          juce::dontSendNotification);

    if (processor.license.getState() == LicenseState::Trial
        || processor.license.getState() == LicenseState::TrialExpired)
        licenseStatusLabel.setText (processor.license.getStatusMessage(), juce::dontSendNotification);
}

void MeloWaveTuneEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
}

void MeloWaveTuneEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    auto titleRow = area.removeFromTop (34);
    titleLabel.setBounds (titleRow.removeFromLeft (260));
    bypassToggle.setBounds (titleRow.removeFromRight (90).withSizeKeepingCentre (90, 24));

    pitchDisplay.setBounds (area.removeFromTop (170));
    area.removeFromTop (10);

    // combos row
    auto comboRow = area.removeFromTop (46);
    const int comboW = comboRow.getWidth() / 5;
    auto placeCombo = [&] (juce::ComboBox& box, juce::Label& label)
    {
        auto cell = comboRow.removeFromLeft (comboW).reduced (3, 0);
        label.setBounds (cell.removeFromTop (16));
        box.setBounds (cell.removeFromTop (26));
    };
    placeCombo (presetBox, presetLabel);
    placeCombo (keyBox, keyLabel);
    placeCombo (scaleBox, scaleLabel);
    placeCombo (voiceBox, voiceLabel);
    placeCombo (modeBox, modeLabel);

    area.removeFromTop (8);

    // sliders: two columns
    auto sliderArea = area.removeFromTop (150);
    auto leftCol = sliderArea.removeFromLeft (sliderArea.getWidth() / 2).reduced (3, 0);
    auto rightCol = sliderArea.reduced (3, 0);
    auto placeSlider = [] (juce::Rectangle<int>& col, juce::Slider& slider, juce::Label& label)
    {
        auto row = col.removeFromTop (36);
        label.setBounds (row.removeFromTop (14));
        slider.setBounds (row.removeFromTop (22));
    };
    placeSlider (leftCol, retuneSlider, retuneLabel);
    placeSlider (leftCol, amountSlider, amountLabel);
    placeSlider (leftCol, humanizeSlider, humanizeLabel);
    placeSlider (leftCol, formantSlider, formantLabel);
    placeSlider (rightCol, mixSlider, mixLabel);
    placeSlider (rightCol, inputGainSlider, inputGainLabel);
    placeSlider (rightCol, outputGainSlider, outputGainLabel);
    latencyLabel.setBounds (rightCol.removeFromTop (36));

    area.removeFromTop (6);

    // licence zone
    licenseStatusLabel.setBounds (area.removeFromTop (20));
    auto keyRow = area.removeFromTop (30);
    buyButton.setBounds (keyRow.removeFromRight (210).reduced (3, 2));
    activateButton.setBounds (keyRow.removeFromRight (90).reduced (3, 2));
    licenseKeyEditor.setBounds (keyRow.reduced (3, 2));
    licenseErrorLabel.setBounds (area.removeFromTop (30));
}
