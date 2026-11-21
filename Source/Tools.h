#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>
#include <utility>
#include <functional>

/** The eight modes in the right-hand column.

    These are *gesture modes over the display*, not extra knobs: with a tool
    armed, dragging in the spore field steers one or two engine parameters at
    once. Vertical drag drives the primary parameter, horizontal drag the
    secondary. Two tools are special-cased: MELT randomises a group of
    parameters by drag distance, and SLEEP is a latching toggle rather than an
    armable brush. */
enum class Tool
{
    gather = 0, bloom, drift, melt, erode, germinate, dissolve, sleep, count
};

struct ToolSpec
{
    Tool             tool;
    const char*      name;
    const char*      subtitle;
    const char*      primaryParam;    // vertical drag; nullptr for special tools
    const char*      secondaryParam;  // horizontal drag; may be nullptr
    bool             invertSecondary;
    bool             isToggle;        // SLEEP
    bool             isRandomiser;    // MELT
};

inline const std::array<ToolSpec, (size_t) Tool::count>& toolSpecs()
{
    static const std::array<ToolSpec, (size_t) Tool::count> specs
    {{
        { Tool::gather,    "GATHER",    "density",  "density",  "scatter",  true,  false, false },
        { Tool::bloom,     "BLOOM",     "size",     "size",     "shape",    false, false, false },
        { Tool::drift,     "DRIFT",     "motion",   "drift",    "stretch",  false, false, false },
        { Tool::melt,      "MELT",      "random",   nullptr,    nullptr,    false, false, true  },
        { Tool::erode,     "ERODE",     "jitter",   "jitter",   "scatter",  false, false, false },
        { Tool::germinate, "GERMINATE", "pitch",    "pitch",    "pitchvar", false, false, false },
        { Tool::dissolve,  "DISSOLVE",  "feedback", "feedback", "mix",      false, false, false },
        { Tool::sleep,     "SLEEP",     "freeze",   "freeze",   nullptr,    false, true,  false },
    }};
    return specs;
}

/** Parameters MELT scrambles, with a per-parameter weight so pitch doesn't
    fly off as violently as density does. */
inline const std::vector<std::pair<juce::String, float>>& meltTargets()
{
    static const std::vector<std::pair<juce::String, float>> t
    {
        { "density",  0.9f },
        { "size",     0.8f },
        { "pitchvar", 0.6f },
        { "scatter",  1.0f },
        { "shape",    0.7f },
        { "feedback", 0.5f },
        { "stretch",  0.4f },
        { "jitter",   0.9f },
        { "drift",    0.7f },
        { "pitch",    0.3f },
    };
    return t;
}
