#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace sporalia
{

/** One factory preset: every automatable value, in real units.

    Stored in real units rather than normalised ones so the table stays
    readable and editable — 410 ms reads as a grain size, 0.187 does not. */
struct Preset
{
    const char* name;
    const char* category;

    float position;    // 0..1
    float lengthSec;
    float pitchSt;
    float density;     // 0..1
    float sizeMs;
    float pitchVarSt;
    float scatter;     // 0..1
    float shape;       // 0..1
    float feedback;    // 0..1
    float stretch;
    float mix;         // 0..1
    float jitter;      // 0..1
    float drift;       // 0..1

    float attackMs;
    float decayMs;
    float sustainDb;
    float releaseSec;

    int   rootNote;
    bool  reverse;
    bool  freeze;
    bool  midiGated;

    float align;       // 0..1 pitch-synchronous grain placement
    float cutoffHz;
    float resonance;   // 0..1
    float filterEnv;   // -1..1 octaves from the envelope
    float keyTrack;    // 0..1
    float spaceSize;   // 0..1
    float spaceMix;    // 0..1

    float germinate;   // 0..1 grain propagation
    float harmony;     // 0..1 consonant snapping of PITCH VAR
    float glideSt;     // semitones travelled per grain
};

/** The factory bank, grouped by category in menu order. */
const std::vector<Preset>& factoryPresets();

/** Category names in the order they should appear in the browser. */
const juce::StringArray& presetCategories();

/** Writes a preset's values into the parameter tree, with proper host
    gestures so automation and undo see the change. */
void applyPreset (juce::AudioProcessorValueTreeState& apvts, const Preset& p);

/** True while the parameters still match the preset. The browser uses this
    to mark a preset as edited, so the header never claims a name for a
    sound the user has since changed. OUTPUT is ignored, since applyPreset
    deliberately leaves it alone. */
bool matchesPreset (const juce::AudioProcessorValueTreeState& apvts, const Preset& p);

} // namespace sporalia
