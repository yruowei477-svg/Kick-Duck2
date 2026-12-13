#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"
#include <array>

// Real-time 60 FPS oscilloscope + interactive Kickstart-style ducking curve display
class ScopeCurveComponent : public juce::Component,
                            private juce::Timer
{
public:
    explicit ScopeCurveComponent (KickDuckAudioProcessor& p)
        : processor (p)
    {
        startTimerHz (60);
    }

    ~ScopeCurveComponent() override
    {
        stopTimer();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // Background panel
        g.setColour (juce::Colour (0xFF0C0E14));
        g.fillRoundedRectangle (bounds, 10.0f);
        g.setColour (KickDuckLookAndFeel::kPanelBorder);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

        const auto plot = bounds.reduced (12.0f, 12.0f);

        // Subtle rhythmic 1/4 grid lines
        g.setColour (juce::Colour (0xFF1E2432));
        for (int i = 1; i < 4; ++i)
        {
            const float gx = plot.getX() + plot.getWidth() * (static_cast<float> (i) / 4.0f);
            g.drawVerticalLine (static_cast<int> (gx), plot.getY(), plot.getBottom());
        }
        for (int i = 1; i < 4; ++i)
        {
            const float gy = plot.getY() + plot.getHeight() * (static_cast<float> (i) / 4.0f);
            g.drawHorizontalLine (static_cast<int> (gy), plot.getX(), plot.getRight());
        }

        // 1) Draw pre-duck (dry) waveform silhouette
        drawWaveform (g, plot, preScope, juce::Colour (0xFF475569).withAlpha (0.35f));

        // 2) Draw post-duck (wet) waveform silhouette
        drawWaveform (g, plot, postScope, KickDuckLookAndFeel::kAccentCyan.withAlpha (0.45f));

        // 3) Draw active ducking curve
        const float mix = processor.apvts.getRawParameterValue ("mix")->load() * 0.01f;
        const auto preset = static_cast<kickduck::CurvePreset> (
            static_cast<int> (processor.apvts.getRawParameterValue ("curve")->load()));
        const float tension = processor.apvts.getRawParameterValue ("tension")->load();
        const float phaseOffset = processor.apvts.getRawParameterValue ("phaseOffset")->load();

        juce::Path curvePath;
        juce::Path fillPath;
        constexpr int numPoints = 200;

        for (int i = 0; i <= numPoints; ++i)
        {
            const float normX = static_cast<float> (i) / static_cast<float> (numPoints);
            const float cGain = kickduck::CurveEngine::evaluate (preset, normX, tension, phaseOffset);
            const float finalGain = kickduck::CurveEngine::applyMix (cGain, mix);

            const float px = plot.getX() + normX * plot.getWidth();
            const float py = plot.getBottom() - finalGain * plot.getHeight();

            if (i == 0)
            {
                curvePath.startNewSubPath (px, py);
                fillPath.startNewSubPath (px, plot.getBottom());
                fillPath.lineTo (px, py);
            }
            else
            {
                curvePath.lineTo (px, py);
                fillPath.lineTo (px, py);
            }
        }
        fillPath.lineTo (plot.getRight(), plot.getBottom());
        fillPath.closeSubPath();

        // Gradient fill under curve
        juce::ColourGradient grad (KickDuckLookAndFeel::kAccentOrange.withAlpha (0.28f),
                                   plot.getX(), plot.getY(),
                                   KickDuckLookAndFeel::kAccentOrange.withAlpha (0.02f),
                                   plot.getX(), plot.getBottom(), false);
        g.setGradientFill (grad);
        g.fillPath (fillPath);

        // Curve stroke
        g.setColour (KickDuckLookAndFeel::kAccentOrange);
        g.strokePath (curvePath, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));

        // 4) Moving playhead cursor
        const float phase = processor.getCurrentPhase();
        const float cursorX = plot.getX() + phase * plot.getWidth();
        const float curGain = kickduck::CurveEngine::applyMix (
            kickduck::CurveEngine::evaluate (preset, phase, tension, phaseOffset), mix);
        const float cursorY = plot.getBottom() - curGain * plot.getHeight();

        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawVerticalLine (static_cast<int> (cursorX), plot.getY(), plot.getBottom());

        g.setColour (KickDuckLookAndFeel::kAccentOrange);
        g.fillEllipse (cursorX - 5.0f, cursorY - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (cursorX - 2.2f, cursorY - 2.2f, 4.4f, 4.4f);

        // Subtle interactive hint in bottom-right corner
        g.setFont (KickDuckLookAndFeel::makeFont (11.0f));
        g.setColour (KickDuckLookAndFeel::kTextMuted.withAlpha (0.6f));
        g.drawText ("Drag: Horizontal = Phase | Vertical = Tension",
                    plot.toNearestInt().removeFromBottom (16),
                    juce::Justification::bottomRight);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStartPos = e.position;
        if (auto* p = processor.apvts.getParameter ("phaseOffset"))
            dragStartPhase = p->convertFrom0to1 (p->getValue());
        if (auto* t = processor.apvts.getParameter ("tension"))
            dragStartTension = t->convertFrom0to1 (t->getValue());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float dx = (e.position.x - dragStartPos.x) / juce::jmax (1.0f, static_cast<float> (getWidth()));
        const float dy = (dragStartPos.y - e.position.y) / juce::jmax (1.0f, static_cast<float> (getHeight()));

        if (auto* p = processor.apvts.getParameter ("phaseOffset"))
        {
            const float nextPhase = juce::jlimit (-0.5f, 0.5f, dragStartPhase - dx);
            p->setValueNotifyingHost (p->convertTo0to1 (nextPhase));
        }

        if (auto* t = processor.apvts.getParameter ("tension"))
        {
            const float nextTension = juce::jlimit (-1.0f, 1.0f, dragStartTension + dy * 2.0f);
            t->setValueNotifyingHost (t->convertTo0to1 (nextTension));
        }
    }

private:
    void timerCallback() override
    {
        processor.copyScopeData (preScope, postScope);
        repaint();
    }

    void drawWaveform (juce::Graphics& g,
                       const juce::Rectangle<float>& plot,
                       const std::array<float, KickDuckAudioProcessor::kScopeSize>& data,
                       juce::Colour colour)
    {
        juce::Path wave;
        const float w = plot.getWidth();
        const float h = plot.getHeight();
        const int n = static_cast<int> (data.size());

        wave.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < n; ++i)
        {
            const float x = plot.getX() + (static_cast<float> (i) / static_cast<float> (n - 1)) * w;
            const float amp = juce::jlimit (0.0f, 1.0f, data[static_cast<size_t>(i)]);
            const float y = plot.getBottom() - amp * h;
            wave.lineTo (x, y);
        }
        wave.lineTo (plot.getRight(), plot.getBottom());
        wave.closeSubPath();

        g.setColour (colour);
        g.fillPath (wave);
    }

    KickDuckAudioProcessor& processor;
    std::array<float, KickDuckAudioProcessor::kScopeSize> preScope {};
    std::array<float, KickDuckAudioProcessor::kScopeSize> postScope {};

    juce::Point<float> dragStartPos;
    float dragStartPhase = 0.0f;
    float dragStartTension = 0.0f;
};
