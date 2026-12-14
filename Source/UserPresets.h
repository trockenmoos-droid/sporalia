#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace sporalia
{

/** User presets: the sounds a player makes themselves.

    One file per preset, in the user's own application data folder, holding
    exactly what a session state holds — every parameter and the sample
    itself. A preset without its sample would be a set of numbers pointing
    into whatever happened to be loaded, which is the bug this instrument
    spent its 1.0.1 fixing. */

/** Where presets live:
      Linux    ~/.config/trockenmoos/Sporalia/Presets
      macOS    ~/Library/Application Support/trockenmoos/Sporalia/Presets
      Windows  %APPDATA%\trockenmoos\Sporalia\Presets
    Created on first use. */
juce::File userPresetFolder();

/** Points the folder somewhere else. For the offline test, which has no
    business writing into the real one. */
void setUserPresetFolder (const juce::File& folder);

/** The file a preset of this name lives in, whether or not it exists. */
juce::File userPresetFile (const juce::String& name);

/** Preset names, sorted the way a person reads a list. */
juce::StringArray userPresetNames();

/** A name that survives being a filename: no separators, no leading dots,
    trimmed, and short enough to show in the header. Empty if nothing
    usable is left. */
juce::String sanitisePresetName (const juce::String& name);

/** File extension, without the dot. */
inline const char* userPresetExtension() { return "sporalia"; }

} // namespace sporalia
