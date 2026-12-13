#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

namespace kickduck
{

enum class CurvePreset : int
{
    NiceAndTight = 0,
    FreeForm,
    ClassicChain,
    SubPunch,
    SharpDrop,
    DeepPump,
    SoftDuck,
    GateStep,
    NumPresets
};

struct CurvePresetInfo
{
    const char* name;
    const char* shortDesc;
};

inline constexpr std::array<CurvePresetInfo, static_cast<size_t>(CurvePreset::NumPresets)> kPresetInfos {{
    { "Nice & Tight",  "Clean EDM punch" },
    { "Free Form",     "Balanced all-around pump" },
    { "Classic Chain", "Compressor-style release" },
    { "Sub Punch",     "Deep sub clearance" },
    { "Sharp Drop",    "Fast recovery for high BPM" },
    { "Deep Pump",     "Heavy dramatic ducking" },
    { "Soft Duck",     "Gentle musical dip" },
    { "Gate Step",     "Rhythmic chopped gate" }
}};

// Pure C++ volume-shaping curve evaluator (no JUCE dependency, real-time safe)
class CurveEngine
{
public:
    // Evaluates gain multiplier in [0.0, 1.0] for normalized phase in [0.0, 1.0).
    // tension: [-1.0, +1.0] warps recovery concavity (negative = snappier, positive = fuller)
    // phaseOffset: [-0.5, +0.5] shifts curve horizontally
    static float evaluate(CurvePreset preset, float phase, float tension = 0.0f, float phaseOffset = 0.0f) noexcept
    {
        float p = wrapPhase(phase + phaseOffset);
        float rawGain = evaluateBaseCurve(preset, p);

        // Apply tension warp while preserving 0 and 1 endpoints
        const float clampedTension = std::clamp(tension, -1.0f, 1.0f);
        if (std::abs(clampedTension) > 1e-4f)
        {
            // Map tension [-1, 1] -> exponent [2.5, 0.4]
            const float exponent = std::pow(2.5f, -clampedTension);
            rawGain = std::pow(std::clamp(rawGain, 0.0f, 1.0f), exponent);
        }

        return std::clamp(rawGain, 0.0f, 1.0f);
    }

    // Applies Mix (0.0 = dry/1.0 gain, 1.0 = full ducking curve)
    static float applyMix(float curveGain, float mix) noexcept
    {
        const float m = std::clamp(mix, 0.0f, 1.0f);
        return 1.0f - m * (1.0f - std::clamp(curveGain, 0.0f, 1.0f));
    }

    static float wrapPhase(float p) noexcept
    {
        float wrapped = p - std::floor(p);
        if (wrapped < 0.0f) wrapped += 1.0f;
        if (wrapped >= 1.0f) wrapped = 0.0f;
        return wrapped;
    }

private:
    static float smoothstep(float edge0, float edge1, float x) noexcept
    {
        if (edge1 <= edge0) return x >= edge1 ? 1.0f : 0.0f;
        float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    static float ramp(float start, float end, float x) noexcept
    {
        if (end <= start) return x >= end ? 1.0f : 0.0f;
        return std::clamp((x - start) / (end - start), 0.0f, 1.0f);
    }

    static float evaluateBaseCurve(CurvePreset preset, float p) noexcept
    {
        // Tiny 1.5% anti-click fade-in at the tail end (0.985 -> 1.0) so looping is seamless
        const float tailFade = (p > 0.985f) ? (1.0f - ramp(0.985f, 1.0f, p)) : 1.0f;

        float g = 1.0f;
        switch (preset)
        {
            case CurvePreset::NiceAndTight:
            {
                // Stays near 0 for the kick transient (0..0.12), smooth concave rise to 1 by 0.65
                if (p < 0.12f)
                    g = 0.0f;
                else if (p < 0.72f)
                    g = std::pow(ramp(0.12f, 0.72f, p), 0.65f);
                else
                    g = 1.0f;
                break;
            }
            case CurvePreset::FreeForm:
            {
                // Immediate smooth S-curve recovery across the whole beat
                if (p < 0.06f)
                    g = 0.0f;
                else
                    g = smoothstep(0.06f, 0.85f, p);
                break;
            }
            case CurvePreset::ClassicChain:
            {
                // Classic analog compressor release: exponential rise from 0
                if (p < 0.05f)
                    g = 0.0f;
                else
                {
                    float t = ramp(0.05f, 0.95f, p);
                    g = 1.0f - std::exp(-4.2f * t);
                    g /= (1.0f - std::exp(-4.2f));
                }
                break;
            }
            case CurvePreset::SubPunch:
            {
                // Holds at 0 for 22% to let big club/hardtek kick sub breathe, then rises cleanly
                if (p < 0.22f)
                    g = 0.0f;
                else if (p < 0.68f)
                    g = smoothstep(0.22f, 0.68f, p);
                else
                    g = 1.0f;
                break;
            }
            case CurvePreset::SharpDrop:
            {
                // Ultra-fast recovery (back to full volume by 0.42) for fast BPM / hardtek
                if (p < 0.08f)
                    g = 0.0f;
                else if (p < 0.42f)
                    g = std::pow(ramp(0.08f, 0.42f, p), 0.75f);
                else
                    g = 1.0f;
                break;
            }
            case CurvePreset::DeepPump:
            {
                // Stays low longer, convex ramp for heavy French-house / EDM pumping
                if (p < 0.28f)
                    g = 0.0f;
                else if (p < 0.92f)
                    g = std::pow(ramp(0.28f, 0.92f, p), 1.45f);
                else
                    g = 1.0f;
                break;
            }
            case CurvePreset::SoftDuck:
            {
                // Never drops fully to silence (floor ~0.25), gentle dip for pads/vocals
                float dip = smoothstep(0.0f, 0.75f, p);
                g = 0.25f + 0.75f * dip;
                break;
            }
            case CurvePreset::GateStep:
            {
                // Rhythmic off-beat gate (silent first 40%, open 45%..95%)
                if (p < 0.40f)
                    g = 0.0f;
                else if (p < 0.46f)
                    g = smoothstep(0.40f, 0.46f, p);
                else if (p < 0.93f)
                    g = 1.0f;
                else
                    g = 1.0f - smoothstep(0.93f, 0.985f, p);
                return std::clamp(g, 0.0f, 1.0f);
            }
            default:
                g = 1.0f;
                break;
        }

        // Only apply tail fade when the curve actually drops near 0 at p=0
        if (preset == CurvePreset::SoftDuck)
        {
            const float floorAtZero = 0.25f;
            const float blendedTail = floorAtZero + (1.0f - floorAtZero) * tailFade;
            return std::min(g, blendedTail);
        }

        return g * tailFade;
    }
};

} // namespace kickduck
