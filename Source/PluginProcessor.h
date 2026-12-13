#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "CurveEngine.h"
#include <array>
#include <atomic>

class KickDuckAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kScopeSize = 256;

    KickDuckAudioProcessor();
    ~KickDuckAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Thread-safe visualization snapshot for the UI (60 FPS polling)
    float getCurrentPhase() const noexcept { return currentPhaseAtomic.load (std::memory_order_relaxed); }
    float getCurrentGain() const noexcept  { return currentGainAtomic.load (std::memory_order_relaxed); }
    bool isSidechainTriggered() const noexcept { return sidechainHitAtomic.load (std::memory_order_relaxed); }

    void copyScopeData (std::array<float, kScopeSize>& preOut,
                        std::array<float, kScopeSize>& postOut) const noexcept;

private:
    double getCycleDurationBeats (int rateIndex) const noexcept;
    void resetFilters();

    double currentSampleRate = 44100.0;

    // Phase & trigger state (audio thread only)
    double freeRunPhase = 0.0;
    double oneShotPhase = 1.0; // >= 1.0 means idle (gain = 1.0)
    bool oneShotActive = false;
    int audioTriggerCooldownSamples = 0;

    // Anti-click gain smoother (~1.5 ms)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoother;

    // 4th-order Linkwitz-Riley crossover for Band Split (duck low end only)
    juce::dsp::LinkwitzRileyFilter<float> lowPassFilter;
    juce::dsp::LinkwitzRileyFilter<float> highPassFilter;
    float lastBandFreq = 180.0f;

    // Cached atomic parameter pointers
    std::atomic<float>* mixParam          = nullptr;
    std::atomic<float>* curveParam        = nullptr;
    std::atomic<float>* rateParam         = nullptr;
    std::atomic<float>* triggerModeParam  = nullptr;
    std::atomic<float>* tensionParam      = nullptr;
    std::atomic<float>* phaseOffsetParam  = nullptr;
    std::atomic<float>* bandSplitOnParam  = nullptr;
    std::atomic<float>* bandFreqParam     = nullptr;
    std::atomic<float>* audioThreshParam  = nullptr;

    // Lock-free phase-aligned oscilloscope buffers (peak per phase bucket)
    std::array<std::atomic<float>, kScopeSize> scopePre {};
    std::array<std::atomic<float>, kScopeSize> scopePost {};
    int lastScopeBin = -1;

    std::atomic<float> currentPhaseAtomic { 0.0f };
    std::atomic<float> currentGainAtomic  { 1.0f };
    std::atomic<bool>  sidechainHitAtomic { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickDuckAudioProcessor)
};
