#include "PluginEditor.h"

KickDuckAudioProcessorEditor::KickDuckAudioProcessorEditor (KickDuckAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      scopeCurve (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (scopeCurve);

    // Rotary knobs
    configureKnob (mixSlider, mixLabel, "MIX", KickDuckLookAndFeel::kAccentOrange);
    mixSlider.setTextValueSuffix (" %");

    configureKnob (tensionSlider, tensionLabel, "TENSION", KickDuckLookAndFeel::kAccentOrange);
    configureKnob (phaseSlider, phaseLabel, "PHASE", KickDuckLookAndFeel::kAccentOrange);

    configureKnob (bandFreqSlider, bandFreqLabel, "BAND FREQ", KickDuckLookAndFeel::kAccentCyan);
    bandFreqSlider.setTextValueSuffix (" Hz");

    configureKnob (audioThreshSlider, audioThreshLabel, "SC THRESH", KickDuckLookAndFeel::kAccentCyan);
    audioThreshSlider.setTextValueSuffix (" dB");

    // ComboBoxes
    for (int i = 0; i < static_cast<int> (kickduck::CurvePreset::NumPresets); ++i)
        curveBox.addItem (kickduck::kPresetInfos[static_cast<size_t>(i)].name, i + 1);
    addAndMakeVisible (curveBox);

    curveLabel.setText ("CURVE", juce::dontSendNotification);
    curveLabel.setFont (KickDuckLookAndFeel::makeFont (11.0f, true));
    curveLabel.setColour (juce::Label::textColourId, KickDuckLookAndFeel::kTextMuted);
    addAndMakeVisible (curveLabel);

    rateBox.addItemList ({ "1/1", "1/2", "1/4", "1/8", "1/16" }, 1);
    addAndMakeVisible (rateBox);

    rateLabel.setText ("SYNC", juce::dontSendNotification);
    rateLabel.setFont (KickDuckLookAndFeel::makeFont (11.0f, true));
    rateLabel.setColour (juce::Label::textColourId, KickDuckLookAndFeel::kTextMuted);
    addAndMakeVisible (rateLabel);

    triggerBox.addItemList ({ "Sync", "MIDI", "Audio" }, 1);
    addAndMakeVisible (triggerBox);

    triggerLabel.setText ("TRIGGER", juce::dontSendNotification);
    triggerLabel.setFont (KickDuckLookAndFeel::makeFont (11.0f, true));
    triggerLabel.setColour (juce::Label::textColourId, KickDuckLookAndFeel::kTextMuted);
    addAndMakeVisible (triggerLabel);

    // Band split toggle button
    bandSplitButton.setClickingTogglesState (true);
    bandSplitButton.setColour (juce::TextButton::buttonOnColourId, KickDuckLookAndFeel::kAccentCyan);
    addAndMakeVisible (bandSplitButton);

    // Bind attachments to APVTS
    mixAtt         = std::make_unique<SliderAttachment> (audioProcessor.apvts, "mix", mixSlider);
    tensionAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "tension", tensionSlider);
    phaseAtt       = std::make_unique<SliderAttachment> (audioProcessor.apvts, "phaseOffset", phaseSlider);
    bandFreqAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "bandFreq", bandFreqSlider);
    audioThreshAtt = std::make_unique<SliderAttachment> (audioProcessor.apvts, "audioThresh", audioThreshSlider);
    curveAtt       = std::make_unique<ComboAttachment>  (audioProcessor.apvts, "curve", curveBox);
    rateAtt        = std::make_unique<ComboAttachment>  (audioProcessor.apvts, "rate", rateBox);
    triggerAtt     = std::make_unique<ComboAttachment>  (audioProcessor.apvts, "triggerMode", triggerBox);
    bandSplitAtt   = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "bandSplitOn", bandSplitButton);

    setResizable (true, true);
    setResizeLimits (660, 420, 1100, 720);
    setSize (760, 480);
}

KickDuckAudioProcessorEditor::~KickDuckAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void KickDuckAudioProcessorEditor::configureKnob (juce::Slider& slider, juce::Label& label,
                                                  const juce::String& title, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);

    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (KickDuckLookAndFeel::makeFont (11.0f, true));
    label.setColour (juce::Label::textColourId, KickDuckLookAndFeel::kTextMuted);
    addAndMakeVisible (label);
}

void KickDuckAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (KickDuckLookAndFeel::kBgDark);

    // Header bar
    auto header = getLocalBounds().removeFromTop (52);
    g.setColour (KickDuckLookAndFeel::kPanelDark);
    g.fillRect (header);
    g.setColour (KickDuckLookAndFeel::kPanelBorder);
    g.drawHorizontalLine (header.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

    // Brand logo text
    g.setFont (KickDuckLookAndFeel::makeFont (20.0f, true));
    g.setColour (KickDuckLookAndFeel::kTextPrimary);
    g.drawText ("KICK", 18, 0, 56, header.getHeight(), juce::Justification::centredLeft);

    g.setColour (KickDuckLookAndFeel::kAccentOrange);
    g.drawText ("DUCK", 70, 0, 70, header.getHeight(), juce::Justification::centredLeft);

    g.setFont (KickDuckLookAndFeel::makeFont (11.0f));
    g.setColour (KickDuckLookAndFeel::kTextMuted);
    g.drawText ("SIDECHAIN VOLUME SHAPER", 142, 2, 200, header.getHeight(), juce::Justification::centredLeft);
}

void KickDuckAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (52).reduced (16, 10);

    // Right side of header: Curve, Sync, Trigger selectors
    auto rightControls = header.removeFromRight (440);
    auto curveArea = rightControls.removeFromLeft (180);
    curveLabel.setBounds (curveArea.removeFromLeft (46));
    curveBox.setBounds (curveArea.reduced (2, 2));

    rightControls.removeFromLeft (10);
    auto rateArea = rightControls.removeFromLeft (115);
    rateLabel.setBounds (rateArea.removeFromLeft (38));
    rateBox.setBounds (rateArea.reduced (2, 2));

    rightControls.removeFromLeft (10);
    auto trigArea = rightControls;
    triggerLabel.setBounds (trigArea.removeFromLeft (56));
    triggerBox.setBounds (trigArea.reduced (2, 2));

    area.reduce (16, 14);

    // Bottom knob strip (136 px)
    auto bottomStrip = area.removeFromBottom (136);
    area.removeFromBottom (12);

    // Main oscilloscope + curve display
    scopeCurve.setBounds (area);

    // Layout bottom strip: Big MIX knob on left + 4 secondary knobs + Band Split toggle
    auto mixArea = bottomStrip.removeFromLeft (148);
    mixLabel.setBounds (mixArea.removeFromTop (18));
    mixSlider.setBounds (mixArea);

    bottomStrip.removeFromLeft (12);

    const int colW = bottomStrip.getWidth() / 5;

    auto tensionArea = bottomStrip.removeFromLeft (colW).reduced (4, 8);
    tensionLabel.setBounds (tensionArea.removeFromTop (16));
    tensionSlider.setBounds (tensionArea);

    auto phaseArea = bottomStrip.removeFromLeft (colW).reduced (4, 8);
    phaseLabel.setBounds (phaseArea.removeFromTop (16));
    phaseSlider.setBounds (phaseArea);

    auto bandToggleArea = bottomStrip.removeFromLeft (colW).reduced (8, 44);
    bandSplitButton.setBounds (bandToggleArea);

    auto bandFreqArea = bottomStrip.removeFromLeft (colW).reduced (4, 8);
    bandFreqLabel.setBounds (bandFreqArea.removeFromTop (16));
    bandFreqSlider.setBounds (bandFreqArea);

    auto threshArea = bottomStrip.reduced (4, 8);
    audioThreshLabel.setBounds (threshArea.removeFromTop (16));
    audioThreshSlider.setBounds (threshArea);
}
