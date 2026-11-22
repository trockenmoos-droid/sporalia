#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace sporalia
{
    /** Sample rate the texture is generated at. The engine resamples from
        here, so the result is identical whatever the host runs at. */
    constexpr double defaultTextureRate = 48000.0;

    /** The texture's fundamental: C3. A granular instrument only plays in
        tune if its source has a known pitch, and ROOT NOTE must name the
        note that plays it untransposed. */
    constexpr double defaultTextureHz   = 130.8128;
    constexpr int    defaultTextureRoot = 48;        // C3

    /** Builds the texture Sporalia loads on startup, so it makes sound the
        moment it is opened rather than sitting silent until a file is picked.

        Synthesised from scratch — no recordings, nothing to license. It is
        deterministic: the same buffer every time, so a preset that points at
        a position in it always finds the same material there.

        Roughly eight seconds of damp ground: a low bed, inharmonic modal
        resonances, rising water drips and a high shimmer. The four layers are
        weighted differently across the length so sweeping POSITION finds
        varied character instead of the same thing everywhere. */
    juce::AudioBuffer<float> generateDefaultTexture();

    /** Name shown in the editor where a loaded filename would go. */
    inline const char* defaultTextureName() { return "moos_generated"; }
}
