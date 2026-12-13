#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"
#include "ScopeCurveComponent.h"

class KickDuckAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit KickDuckAudioProcessorEditor (KickDuckAudioProcessor&);
    ~KickDuckAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void configureKnob (juce::Slider& slider, juce::Label& label,
                        const juce::String& title, juce::Colour accent);

    KickDuckAudioProcessor& audioProcessor;
    KickDuckLookAndFeel lookAndFeel;
    ScopeCurveComponent scopeCurve;

    // Main controls
    juce::Slider mixSlider;
    juce::Label  mixLabel;

    juce::Slider tensionSlider;
    juce::Label  tensionLabel;

    juce::Slider phaseSlider;
    juce::Label  phaseLabel;

    juce::Slider bandFreqSlider;
    juce::Label  bandFreqLabel;

    juce::Slider audioThreshSlider;
    juce::Label  audioThreshLabel;

    juce::ComboBox curveBox;
    juce::Label    curveLabel;

    juce::ComboBox rateBox;
    juce::Label    rateLabel;

    juce::ComboBox triggerBox;
    juce::Label    triggerLabel;

    juce::TextButton bandSplitButton { "BAND SPLIT" };

    // APVTS attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> mixAtt;
    std::unique_ptr<SliderAttachment> tensionAtt;
    std::unique_ptr<SliderAttachment> phaseAtt;
    std::unique_ptr<SliderAttachment> bandFreqAtt;
    std::unique_ptr<SliderAttachment> audioThreshAtt;
    std::unique_ptr<ComboAttachment>  curveAtt;
    std::unique_ptr<ComboAttachment>  rateAtt;
    std::unique_ptr<ComboAttachment>  triggerAtt;
    std::unique_ptr<ButtonAttachment> bandSplitAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickDuckAudioProcessorEditor)
};
