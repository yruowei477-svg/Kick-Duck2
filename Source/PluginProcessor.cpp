#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::StringArray kRateChoices { "1/1", "1/2", "1/4", "1/8", "1/16" };
    const juce::StringArray kTriggerChoices { "Sync", "MIDI", "Audio" };
}

KickDuckAudioProcessor::KickDuckAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "KickDuckParams", createParameterLayout())
{
    mixParam         = apvts.getRawParameterValue ("mix");
    curveParam       = apvts.getRawParameterValue ("curve");
    rateParam        = apvts.getRawParameterValue ("rate");
    triggerModeParam = apvts.getRawParameterValue ("triggerMode");
    tensionParam     = apvts.getRawParameterValue ("tension");
    phaseOffsetParam = apvts.getRawParameterValue ("phaseOffset");
    bandSplitOnParam = apvts.getRawParameterValue ("bandSplitOn");
    bandFreqParam    = apvts.getRawParameterValue ("bandFreq");
    audioThreshParam = apvts.getRawParameterValue ("audioThresh");

    for (int i = 0; i < kScopeSize; ++i)
    {
        scopePre[static_cast<size_t>(i)].store (0.0f, std::memory_order_relaxed);
        scopePost[static_cast<size_t>(i)].store (0.0f, std::memory_order_relaxed);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout KickDuckAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray curveNames;
    for (const auto& info : kickduck::kPresetInfos)
        curveNames.add (info.name);

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "curve", 1 }, "Curve", curveNames, 0));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "rate", 1 }, "Sync Rate", kRateChoices, 2)); // Default 1/4

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "triggerMode", 1 }, "Trigger", kTriggerChoices, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "tension", 1 }, "Tension",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "phaseOffset", 1 }, "Phase",
        juce::NormalisableRange<float> (-0.5f, 0.5f, 0.005f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bandSplitOn", 1 }, "Band Split", false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "bandFreq", 1 }, "Band Freq",
        juce::NormalisableRange<float> (30.0f, 1000.0f, 1.0f, 0.35f), 180.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "audioThresh", 1 }, "Audio Thresh",
        juce::NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -18.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    return { params.begin(), params.end() };
}

bool KickDuckAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != mainOut)
        return false;

    // Optional external sidechain bus (disabled, mono, or stereo)
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.inputBuses[1];
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void KickDuckAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    // 1.5 ms anti-click smoother
    gainSmoother.reset (currentSampleRate, 0.0015);
    gainSmoother.setCurrentAndTargetValue (1.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = currentSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (1, samplesPerBlock));
    spec.numChannels      = static_cast<juce::uint32> (std::max (1, getTotalNumOutputChannels()));

    lowPassFilter.prepare (spec);
    lowPassFilter.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    highPassFilter.prepare (spec);
    highPassFilter.setType (juce::dsp::LinkwitzRileyFilterType::highpass);

    lastBandFreq = bandFreqParam != nullptr ? bandFreqParam->load() : 180.0f;
    lowPassFilter.setCutoffFrequency (lastBandFreq);
    highPassFilter.setCutoffFrequency (lastBandFreq);
    resetFilters();

    freeRunPhase = 0.0;
    oneShotPhase = 1.0;
    oneShotActive = false;
    audioTriggerCooldownSamples = 0;
    lastScopeBin = -1;
}

void KickDuckAudioProcessor::releaseResources()
{
    resetFilters();
}

void KickDuckAudioProcessor::resetFilters()
{
    lowPassFilter.reset();
    highPassFilter.reset();
}

double KickDuckAudioProcessor::getCycleDurationBeats (int rateIndex) const noexcept
{
    switch (rateIndex)
    {
        case 0: return 4.0;   // 1/1 (1 bar in 4/4)
        case 1: return 2.0;   // 1/2
        case 2: return 1.0;   // 1/4 (1 beat - classic 4-on-the-floor kick)
        case 3: return 0.5;   // 1/8
        case 4: return 0.25;  // 1/16
        default: return 1.0;
    }
}

void KickDuckAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainBus = getBusBuffer (buffer, true, 0);
    const int numChannels = mainBus.getNumChannels();
    const int numSamples  = mainBus.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    // Optional external sidechain buffer
    const bool hasSidechain = (getBusCount (true) > 1
                               && getBus (true, 1) != nullptr
                               && getBus (true, 1)->isEnabled());
    juce::AudioBuffer<float> sidechainBus;
    if (hasSidechain)
        sidechainBus = getBusBuffer (buffer, true, 1);

    // Read parameters once per block
    const float mix         = mixParam->load (std::memory_order_relaxed) * 0.01f;
    const auto  curvePreset = static_cast<kickduck::CurvePreset> (static_cast<int> (curveParam->load (std::memory_order_relaxed)));
    const int   rateIndex   = static_cast<int> (rateParam->load (std::memory_order_relaxed));
    const int   triggerMode = static_cast<int> (triggerModeParam->load (std::memory_order_relaxed)); // 0=Sync, 1=MIDI, 2=Audio
    const float tension     = tensionParam->load (std::memory_order_relaxed);
    const float phaseOffset = phaseOffsetParam->load (std::memory_order_relaxed);
    const bool  bandSplitOn = bandSplitOnParam->load (std::memory_order_relaxed) >= 0.5f;
    const float bandFreq    = bandFreqParam->load (std::memory_order_relaxed);
    const float audioThreshLin = juce::Decibels::decibelsToGain (audioThreshParam->load (std::memory_order_relaxed));

    if (std::abs (bandFreq - lastBandFreq) > 0.1f)
    {
        lastBandFreq = bandFreq;
        lowPassFilter.setCutoffFrequency (bandFreq);
        highPassFilter.setCutoffFrequency (bandFreq);
    }

    // Query host transport info
    double bpm = 128.0;
    bool hostIsPlaying = false;
    double hostPpqStart = 0.0;
    bool hasPpq = false;

    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            if (const auto b = pos->getBpm(); b.hasValue() && *b > 1.0)
                bpm = *b;
            hostIsPlaying = pos->getIsPlaying();
            if (const auto ppq = pos->getPpqPosition(); ppq.hasValue())
            {
                hostPpqStart = *ppq;
                hasPpq = true;
            }
        }
    }

    const double cycleBeats = getCycleDurationBeats (rateIndex);
    const double beatsPerSample = (bpm / 60.0) / currentSampleRate;
    const double phasePerSample = beatsPerSample / cycleBeats;

    // Collect MIDI note-on sample offsets for MIDI trigger mode
    auto midiIt = midiMessages.cbegin();
    const auto midiEnd = midiMessages.cend();

    // Cooldown for Audio trigger (~50 ms to avoid double-triggering on a single kick)
    const int cooldownSamples = static_cast<int> (currentSampleRate * 0.05);
    bool hitThisBlock = false;

    float lastGainForUi = 1.0f;
    float lastPhaseForUi = 0.0f;

    for (int s = 0; s < numSamples; ++s)
    {
        // Advance MIDI iterator up to current sample
        while (midiIt != midiEnd && (*midiIt).samplePosition <= s)
        {
            const auto msg = (*midiIt).getMessage();
            if (triggerMode == 1 && msg.isNoteOn())
            {
                oneShotPhase = 0.0;
                oneShotActive = true;
                hitThisBlock = true;
            }
            ++midiIt;
        }

        // Audio Sidechain trigger detection
        if (triggerMode == 2)
        {
            if (audioTriggerCooldownSamples > 0)
            {
                --audioTriggerCooldownSamples;
            }
            else if (hasSidechain && sidechainBus.getNumChannels() > 0)
            {
                float scPeak = 0.0f;
                for (int ch = 0; ch < sidechainBus.getNumChannels(); ++ch)
                    scPeak = std::max (scPeak, std::abs (sidechainBus.getSample (ch, s)));

                if (scPeak >= audioThreshLin)
                {
                    oneShotPhase = 0.0;
                    oneShotActive = true;
                    audioTriggerCooldownSamples = cooldownSamples;
                    hitThisBlock = true;
                }
            }
        }

        // Compute current normalized phase [0, 1)
        float phase = 0.0f;
        float targetGain = 1.0f;

        if (triggerMode == 0) // Sync mode
        {
            if (hostIsPlaying && hasPpq)
            {
                const double ppq = hostPpqStart + static_cast<double> (s) * beatsPerSample;
                phase = kickduck::CurveEngine::wrapPhase (static_cast<float> (ppq / cycleBeats));
                freeRunPhase = phase;
            }
            else
            {
                phase = static_cast<float> (freeRunPhase);
                freeRunPhase = kickduck::CurveEngine::wrapPhase (static_cast<float> (freeRunPhase + phasePerSample));
            }

            const float curveVal = kickduck::CurveEngine::evaluate (curvePreset, phase, tension, phaseOffset);
            targetGain = kickduck::CurveEngine::applyMix (curveVal, mix);
        }
        else // MIDI or Audio one-shot trigger mode
        {
            if (oneShotActive)
            {
                phase = static_cast<float> (oneShotPhase);
                const float curveVal = kickduck::CurveEngine::evaluate (curvePreset, phase, tension, phaseOffset);
                targetGain = kickduck::CurveEngine::applyMix (curveVal, mix);

                oneShotPhase += phasePerSample;
                if (oneShotPhase >= 1.0)
                {
                    oneShotPhase = 1.0;
                    oneShotActive = false;
                }
            }
            else
            {
                phase = 0.0f;
                targetGain = 1.0f;
            }
        }

        gainSmoother.setTargetValue (targetGain);
        const float smoothedGain = gainSmoother.getNextValue();

        // Process audio channels (full-band or Linkwitz-Riley low-band ducking)
        float preMonoAbs = 0.0f;
        float postMonoAbs = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float inSample = mainBus.getSample (ch, s);
            preMonoAbs = std::max (preMonoAbs, std::abs (inSample));

            float outSample = 0.0f;
            if (bandSplitOn)
            {
                const float low  = lowPassFilter.processSample (ch, inSample);
                const float high = highPassFilter.processSample (ch, inSample);
                // Linkwitz-Riley 4th-order lowpass + highpass sums flat in-phase!
                outSample = (low * smoothedGain) + high;
            }
            else
            {
                outSample = inSample * smoothedGain;
            }

            mainBus.setSample (ch, s, outSample);
            postMonoAbs = std::max (postMonoAbs, std::abs (outSample));
        }

        // Write peak into phase-aligned oscilloscope bin
        const int bin = std::clamp (static_cast<int> (phase * static_cast<float> (kScopeSize)), 0, kScopeSize - 1);
        if (bin != lastScopeBin)
        {
            scopePre[static_cast<size_t>(bin)].store (preMonoAbs, std::memory_order_relaxed);
            scopePost[static_cast<size_t>(bin)].store (postMonoAbs, std::memory_order_relaxed);
            lastScopeBin = bin;
        }
        else
        {
            const float prevPre = scopePre[static_cast<size_t>(bin)].load (std::memory_order_relaxed);
            if (preMonoAbs > prevPre)
                scopePre[static_cast<size_t>(bin)].store (preMonoAbs, std::memory_order_relaxed);

            const float prevPost = scopePost[static_cast<size_t>(bin)].load (std::memory_order_relaxed);
            if (postMonoAbs > prevPost)
                scopePost[static_cast<size_t>(bin)].store (postMonoAbs, std::memory_order_relaxed);
        }

        lastGainForUi = smoothedGain;
        lastPhaseForUi = phase;
    }

    currentPhaseAtomic.store (lastPhaseForUi, std::memory_order_relaxed);
    currentGainAtomic.store (lastGainForUi, std::memory_order_relaxed);
    sidechainHitAtomic.store (hitThisBlock, std::memory_order_relaxed);
}

void KickDuckAudioProcessor::copyScopeData (std::array<float, kScopeSize>& preOut,
                                            std::array<float, kScopeSize>& postOut) const noexcept
{
    for (int i = 0; i < kScopeSize; ++i)
    {
        preOut[static_cast<size_t>(i)]  = scopePre[static_cast<size_t>(i)].load (std::memory_order_relaxed);
        postOut[static_cast<size_t>(i)] = scopePost[static_cast<size_t>(i)].load (std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* KickDuckAudioProcessor::createEditor()
{
    return new KickDuckAudioProcessorEditor (*this);
}

void KickDuckAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void KickDuckAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KickDuckAudioProcessor();
}
