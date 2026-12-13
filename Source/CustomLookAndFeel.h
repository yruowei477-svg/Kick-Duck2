#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class KickDuckLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour kBgDark      { 0xFF101218 };
    static inline const juce::Colour kPanelDark   { 0xFF181C25 };
    static inline const juce::Colour kPanelBorder { 0xFF282E3D };
    static inline const juce::Colour kAccentOrange{ 0xFFFF6B2B };
    static inline const juce::Colour kAccentCyan  { 0xFF2DD4BF };
    static inline const juce::Colour kTextPrimary { 0xFFF1F5F9 };
    static inline const juce::Colour kTextMuted   { 0xFF94A3B8 };

    static juce::Font makeFont (float height, bool bold = false)
    {
       #if JUCE_MAJOR_VERSION >= 8
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
       #else
        return juce::Font (height, bold ? juce::Font::bold : juce::Font::plain);
       #endif
    }

    KickDuckLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, kBgDark);
        setColour (juce::ComboBox::backgroundColourId, kPanelDark);
        setColour (juce::ComboBox::outlineColourId, kPanelBorder);
        setColour (juce::ComboBox::textColourId, kTextPrimary);
        setColour (juce::ComboBox::arrowColourId, kAccentOrange);
        setColour (juce::PopupMenu::backgroundColourId, kPanelDark);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccentOrange.withAlpha (0.25f));
        setColour (juce::PopupMenu::textColourId, kTextPrimary);
        setColour (juce::TextButton::buttonColourId, kPanelDark);
        setColour (juce::TextButton::buttonOnColourId, kAccentOrange);
        setColour (juce::TextButton::textColourOffId, kTextMuted);
        setColour (juce::TextButton::textColourOnId, kBgDark);
        setColour (juce::Slider::textBoxTextColourId, kTextPrimary);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, const float rotaryStartAngle,
                           const float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax (3.0f, radius * 0.14f);
        const float arcRadius = radius - lineW * 0.5f;
        const float toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Track background arc
        juce::Path bgArc;
        bgArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (kPanelBorder);
        g.strokePath (bgArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        // Active value arc
        const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const auto activeColour = accent.isTransparent() ? kAccentOrange : accent;

        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                              rotaryStartAngle, toAngle, true);
        g.setColour (activeColour);
        g.strokePath (valArc, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));

        // Inner dial body
        const float innerRadius = arcRadius - lineW * 1.15f;
        g.setColour (kPanelDark);
        g.fillEllipse (centre.x - innerRadius, centre.y - innerRadius,
                       innerRadius * 2.0f, innerRadius * 2.0f);
        g.setColour (kPanelBorder.brighter (0.15f));
        g.drawEllipse (centre.x - innerRadius, centre.y - innerRadius,
                       innerRadius * 2.0f, innerRadius * 2.0f, 1.0f);

        // Pointer notch
        juce::Path pointer;
        const float pointerLen = innerRadius * 0.62f;
        pointer.addRoundedRectangle (-1.5f, -innerRadius + 3.0f, 3.0f, pointerLen, 1.5f);
        pointer.applyTransform (juce::AffineTransform::rotation (toAngle).translated (centre.x, centre.y));
        g.setColour (kTextPrimary);
        g.fillPath (pointer);
    }
};
