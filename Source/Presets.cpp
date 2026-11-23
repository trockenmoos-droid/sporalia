#include "Presets.h"

namespace sporalia
{

// The startup texture is deterministic, so a position always finds the same
// material. These presets are composed against its layout:
//
//   0.00 - 0.20   low bed, dense and dark      -> kicks, bass
//   0.20 - 0.45   modal strikes, pitched       -> keys, wood, bells
//   0.45 - 0.70   drips and midrange air       -> percussion, fx
//   0.70 - 1.00   shimmer and high air         -> pads, shine
//
// They still work on a user's own sample, since position is normalised —
// they just stop being composed for what is under them.

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p
    {
        // name                 category      pos    len   pitch  dens   size  pvar  scat  shape   fb  strch  mix   jit  drift   A      D     S     R    root  rev   frz   gate
        // ---- DRUMS: frozen playhead so every hit reads from the same spot ----
        { "spore kick",        "Drums",      0.08f, 0.35f, -12.0f, 0.88f,  30.f, 0.2f, 0.03f,0.05f,0.00f, 0.0f, 0.80f,0.00f,0.00f,   0.5f,  70.f, -60.f, 0.06f,  48, false, true,  true, 1.00f,   1800.f, 0.12f, -0.35f, 0.00f, 0.30f, 0.10f, 0.00f, 0.00f, +0.0f },
        { "wet thud",          "Drums",      0.15f, 0.50f,  -7.0f, 0.80f,  45.f, 0.4f, 0.06f,0.18f,0.15f, 0.0f, 0.80f,0.02f,0.00f,   1.0f, 110.f, -60.f, 0.12f,  48, false, true,  true, 1.00f,   2600.f, 0.10f, -0.30f, 0.00f, 0.35f, 0.14f, 0.00f, 0.00f, -1.5f },
        { "bark snap",         "Drums",      0.30f, 0.30f,   0.0f, 0.90f,  14.f, 1.2f, 0.12f,0.08f,0.10f, 0.0f, 0.78f,0.06f,0.00f,   0.5f,  50.f, -60.f, 0.09f,  48, false, true,  true, 1.00f,   6500.f, 0.16f, -0.22f, 0.00f, 0.38f, 0.18f, 0.00f, 0.00f, +0.0f },
        { "stone tap",         "Drums",      0.52f, 0.25f,   7.0f, 0.85f,   9.f, 0.6f, 0.08f,0.03f,0.05f, 0.0f, 0.74f,0.04f,0.00f,   0.5f,  35.f, -60.f, 0.05f,  48, false, true,  true, 1.00f,   9500.f, 0.12f, -0.18f, 0.00f, 0.40f, 0.20f, 0.00f, 0.00f, +2.0f },

        // ---- BASS: big grains, tight pitch, low scatter so it stays centred ----
        { "root bass",         "Bass",       0.10f, 1.20f, 0.0f, 0.92f, 120.f, 0.04f, 0.08f,0.50f,0.08f, 0.35f,1.00f,0.02f,0.03f,   4.0f, 300.f,  -2.0f, 0.25f,  48, false, false, true, 1.00f,   1900.f, 0.14f, +0.18f, 0.35f, 0.25f, 0.06f, 0.00f, 0.00f, +0.0f },
        { "mycelium sub",      "Bass",       0.06f, 0.90f, -12.0f, 0.95f, 180.f, 0.03f, 0.05f,0.60f,0.12f, 0.20f,1.00f,0.01f,0.00f,   8.0f, 400.f,  -1.0f, 0.35f,  48, false, false, true, 1.00f,   2000.f, 0.10f, +0.10f, 0.25f, 0.20f, 0.05f, 0.22f, 1.00f, +0.0f },
        { "damp growl",        "Bass",       0.22f, 1.00f, 0.0f, 0.86f,  70.f, 0.25f, 0.18f,0.30f,0.30f, 0.50f,0.76f,0.06f,0.05f,   3.0f, 250.f,  -4.0f, 0.30f,  48, false, false, true, 1.00f,   2400.f, 0.30f, +0.28f, 0.45f, 0.30f, 0.10f, 0.00f, 0.00f, -0.8f },
        { "peat walk",         "Bass",       0.13f, 0.80f, 0.0f, 0.84f,  55.f, 0.08f, 0.12f,0.22f,0.05f, 0.60f,1.00f,0.04f,0.02f,   2.0f, 180.f,  -8.0f, 0.20f,  48, false, false, true, 1.00f,   1900.f, 0.18f, +0.25f, 0.40f, 0.28f, 0.08f, 0.00f, 0.00f, +0.0f },

        // ---- PADS ----
        { "forest floor drift","Pads",       0.327f,7.34f,   0.0f, 0.67f, 410.f, 0.45f, 0.68f,0.73f,0.41f, 1.42f,0.63f,0.31f,0.00f,   8.0f, 326.f,   0.0f, 1.82f,  48, false, false, true, 0.90f,   9000.f, 0.06f, +0.10f, 0.25f, 0.55f, 0.30f, 0.18f, 0.75f, +0.0f },
        { "moss blanket",      "Pads",       0.78f, 6.00f,  0.0f, 0.80f, 700.f, 0.35f, 0.85f,0.90f,0.45f, 0.60f,0.98f,0.10f,0.30f, 600.f,1200.f,  -3.0f, 3.00f,  48, false, false, true, 0.88f,   7000.f, 0.05f, +0.08f, 0.20f, 0.70f, 0.42f, 0.30f, 0.90f, +0.0f },
        { "canopy haze",       "Pads",       0.85f, 4.50f,   0.0f, 0.75f, 500.f,1.20f, 0.90f,0.85f,0.35f, 0.90f,0.60f,0.14f,0.45f, 900.f,1500.f,  -4.0f, 4.00f,  48, false, false, true, 0.82f,  12000.f, 0.06f, +0.12f, 0.30f, 0.75f, 0.46f, 0.45f, 1.00f, +1.2f },
        { "slow bloom",        "Pads",       0.45f, 5.50f,   0.0f, 0.72f, 620.f, 0.25f, 0.70f,0.95f,0.30f, 0.45f,0.76f,0.06f,0.20f,1400.f,2000.f,  -2.0f, 3.50f,  48, false, false, true, 0.92f,   6000.f, 0.05f, +0.22f, 0.20f, 0.68f, 0.40f, 0.55f, 1.00f, +0.0f },
        { "lichen wash",       "Pads",       0.60f, 5.00f,  0.0f, 0.78f, 850.f, 0.70f, 0.80f,0.80f,0.50f, 0.30f,1.00f,0.10f,0.35f, 800.f,1800.f,  -3.0f, 5.00f,  48, false, false, true, 0.86f,   8000.f, 0.07f, +0.10f, 0.25f, 0.72f, 0.44f, 0.35f, 0.85f, +0.0f },

        // ---- KEYS: low pitch variance so the played note stays legible ----
        { "struck wood",       "Keys",       0.26f, 1.20f,   0.0f, 0.78f,  90.f, 0.12f, 0.35f,0.15f,0.12f, 0.40f,0.95f,0.04f,0.00f,   1.0f, 350.f, -20.0f, 0.80f,  48, false, false, true, 0.96f,   5500.f, 0.12f, +0.35f, 0.45f, 0.42f, 0.22f, 0.00f, 0.60f, +0.0f },
        { "hollow keys",       "Keys",       0.35f, 2.00f,   0.0f, 0.74f, 220.f, 0.06f, 0.30f,0.35f,0.25f, 0.60f,0.90f,0.03f,0.05f,   4.0f, 500.f, -12.0f, 1.20f,  48, false, false, true, 0.96f,   7000.f, 0.10f, +0.28f, 0.40f, 0.45f, 0.26f, 0.10f, 0.80f, +0.0f },
        { "glass bells",       "Keys",       0.30f, 1.50f,  12.0f, 0.70f, 180.f, 0.05f, 0.40f,0.25f,0.20f, 0.50f,0.90f,0.02f,0.00f,   2.0f, 700.f, -16.0f, 1.60f,  48, false, false, true, 0.98f,  11000.f, 0.08f, +0.20f, 0.50f, 0.55f, 0.32f, 0.40f, 1.00f, +0.0f },
        { "dew chime",         "Keys",       0.55f, 1.80f,  12.0f, 0.68f, 140.f, 0.15f, 0.50f,0.30f,0.30f, 0.70f,0.78f,0.05f,0.10f,   2.0f, 900.f, -18.0f, 2.20f,  48, false, false, true, 0.97f,  13000.f, 0.09f, +0.25f, 0.50f, 0.60f, 0.36f, 0.50f, 1.00f, +3.0f },

        // ---- PERCUSSION: tiny grains, heavy jitter, wide ----
        { "twig scatter",      "Percussion", 0.45f, 2.00f,   0.0f, 0.80f,  20.f,4.0f, 0.75f,0.06f,0.08f, 1.50f,0.85f,0.80f,0.10f,   1.0f, 120.f, -40.0f, 0.35f,  48, false, false, true, 0.45f,   9000.f, 0.10f, -0.10f, 0.20f, 0.40f, 0.20f, 0.25f, 0.55f, +0.0f },
        { "shell rattle",      "Percussion", 0.58f, 1.50f,  7.0f, 0.85f,  14.f, 3.0f, 0.65f,0.05f,0.05f, 2.00f,0.82f,0.90f,0.15f,   0.5f,  90.f, -45.0f, 0.25f,  48, false, false, true, 0.40f,  12000.f, 0.12f, -0.08f, 0.20f, 0.38f, 0.18f, 0.15f, 0.40f, +4.0f },
        { "drip pattern",      "Percussion", 0.52f, 2.50f,   0.0f, 0.62f,  60.f, 2.0f, 0.60f,0.12f,0.20f, 1.00f,0.85f,0.70f,0.20f,   1.0f, 200.f, -35.0f, 0.60f,  48, false, false, true, 0.60f,   7500.f, 0.14f, -0.12f, 0.25f, 0.48f, 0.26f, 0.20f, 0.70f, +7.0f },
        { "husk shaker",       "Percussion", 0.68f, 1.20f,  12.0f, 0.90f,  10.f,5.0f, 0.80f,0.04f,0.03f, 2.50f,0.80f,0.95f,0.25f,   0.5f,  70.f, -50.0f, 0.20f,  48, false, false, true, 0.35f,  14000.f, 0.08f, -0.05f, 0.15f, 0.35f, 0.16f, 0.10f, 0.30f, +0.0f },

        // ---- DRONES: ungated, so they run without MIDI ----
        { "deep humus",        "Drones",     0.08f, 3.00f, -12.0f, 0.85f, 900.f, 0.12f, 0.50f,0.90f,0.55f, 0.15f,1.00f,0.05f,0.15f,   8.0f, 326.f,   0.0f, 1.82f,  48, false, false, false, 0.92f,   5000.f, 0.08f, +0.00f, 0.00f, 0.78f, 0.45f, 0.20f, 0.90f, +0.0f },
        { "bog hum",           "Drones",     0.20f, 4.00f, -7.0f, 0.80f, 700.f, 0.35f, 0.60f,0.85f,0.60f, 0.25f,1.00f,0.08f,0.25f,   8.0f, 326.f,   0.0f, 1.82f,  48, false, false, false, 0.90f,   5500.f, 0.10f, +0.00f, 0.00f, 0.80f, 0.48f, 0.30f, 0.85f, +0.0f },
        { "cave breath",       "Drones",     0.60f, 5.00f,  0.0f, 0.76f,1100.f, 0.80f, 0.75f,0.90f,0.50f, 0.12f,0.95f,0.10f,0.40f,   8.0f, 326.f,   0.0f, 1.82f,  48, false, false, false, 0.88f,   7500.f, 0.08f, +0.00f, 0.00f, 0.85f, 0.52f, 0.40f, 0.95f, +0.0f },
        { "endless moor",      "Drones",     0.40f, 8.00f,  -5.0f, 0.82f,1400.f, 0.40f, 0.70f,0.92f,0.65f, 0.08f,1.00f,0.06f,0.50f,   8.0f, 326.f,   0.0f, 1.82f,  48, false, false, false, 0.90f,   6000.f, 0.09f, +0.00f, 0.00f, 0.88f, 0.50f, 0.50f, 1.00f, +0.0f },

        // ---- FX ----
        { "spore cloud",       "FX",         0.50f, 4.00f,   0.0f, 0.90f,  60.f,24.0f, 0.95f,0.50f,0.45f, 1.80f,0.78f,0.85f,0.60f,  50.f, 800.f,  -8.0f, 2.50f,  48, false, false, true, 0.25f,  10000.f, 0.10f, +0.15f, 0.20f, 0.65f, 0.40f, 0.85f, 0.65f, +0.0f },
        { "reverse bloom",     "FX",         0.55f, 3.50f,  0.0f, 0.78f, 450.f,7.0f, 0.85f,0.70f,0.50f, 1.20f,0.88f,0.50f,0.40f, 400.f,1500.f,  -5.0f, 3.00f,  48, true,  false, true, 0.55f,   8000.f, 0.08f, +0.12f, 0.20f, 0.75f, 0.46f, 0.60f, 0.80f, -6.0f },
        { "dissolve",          "FX",         0.70f, 3.00f,   7.0f, 0.72f, 300.f,12.0f, 0.90f,0.75f,0.75f, 0.50f,0.86f,0.60f,0.55f, 200.f,1200.f, -10.0f, 4.00f,  48, false, false, true, 0.40f,   9500.f, 0.12f, +0.10f, 0.25f, 0.80f, 0.50f, 0.70f, 0.45f, +9.0f },
        { "time moss",         "FX",         0.35f, 6.00f,  0.0f, 0.68f, 800.f,3.0f, 0.80f,0.88f,0.70f, 0.05f,0.80f,0.40f,0.30f, 700.f,2000.f,  -4.0f, 5.00f,  48, false, false, true, 0.70f,   5000.f, 0.09f, +0.08f, 0.15f, 0.82f, 0.52f, 0.45f, 0.90f, +0.0f },
        { "granular rain",     "FX",         0.62f, 3.00f,   12.0f, 0.95f,  25.f,19.0f, 0.92f,0.10f,0.30f, 3.00f,0.80f,0.95f,0.50f,  10.f, 400.f, -14.0f, 1.20f,  48, false, false, true, 0.30f,  13000.f, 0.10f, -0.10f, 0.30f, 0.62f, 0.38f, 0.35f, 0.70f, -12.0f },
    };
    return p;
}

const juce::StringArray& presetCategories()
{
    static const juce::StringArray cats
        { "Drums", "Bass", "Pads", "Keys", "Percussion", "Drones", "FX" };
    return cats;
}

namespace
{
    void setParam (juce::AudioProcessorValueTreeState& apvts,
                   const char* id, float realValue)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (realValue));
            p->endChangeGesture();
        }
    }
}

bool matchesPreset (const juce::AudioProcessorValueTreeState& apvts, const Preset& p)
{
    auto near = [&apvts] (const char* id, float expected)
    {
        auto* raw = apvts.getRawParameterValue (id);
        if (raw == nullptr)
            return true;

        const float actual = raw->load();
        const float scale = juce::jmax (1.0f, std::abs (expected));
        return std::abs (actual - expected) <= 0.001f * scale;
    };

    return near ("position",  p.position)
        && near ("length",    p.lengthSec)
        && near ("pitch",     p.pitchSt)
        && near ("density",   p.density)
        && near ("size",      p.sizeMs)
        && near ("pitchvar",  p.pitchVarSt)
        && near ("scatter",   p.scatter)
        && near ("shape",     p.shape)
        && near ("feedback",  p.feedback)
        && near ("stretch",   p.stretch)
        && near ("mix",       p.mix)
        && near ("jitter",    p.jitter)
        && near ("drift",     p.drift)
        && near ("attack",    p.attackMs)
        && near ("decay",     p.decayMs)
        && near ("sustain",   p.sustainDb)
        && near ("release",   p.releaseSec)
        && near ("rootnote",  (float) p.rootNote)
        && near ("reverse",   p.reverse   ? 1.0f : 0.0f)
        && near ("freeze",    p.freeze    ? 1.0f : 0.0f)
        && near ("midigated", p.midiGated ? 1.0f : 0.0f)
        && near ("align",      p.align)
        && near ("cutoff",     p.cutoffHz)
        && near ("resonance",  p.resonance)
        && near ("filterenv",  p.filterEnv)
        && near ("keytrack",   p.keyTrack)
        && near ("reverbsize", p.spaceSize)
        && near ("reverbmix",  p.spaceMix)
        && near ("germinate",  p.germinate)
        && near ("harmony",    p.harmony)
        && near ("glide",      p.glideSt);
}

void applyPreset (juce::AudioProcessorValueTreeState& apvts, const Preset& p)
{
    setParam (apvts, "position",  p.position);
    setParam (apvts, "length",    p.lengthSec);
    setParam (apvts, "pitch",     p.pitchSt);
    setParam (apvts, "density",   p.density);
    setParam (apvts, "size",      p.sizeMs);
    setParam (apvts, "pitchvar",  p.pitchVarSt);
    setParam (apvts, "scatter",   p.scatter);
    setParam (apvts, "shape",     p.shape);
    setParam (apvts, "feedback",  p.feedback);
    setParam (apvts, "stretch",   p.stretch);
    setParam (apvts, "mix",       p.mix);
    setParam (apvts, "jitter",    p.jitter);
    setParam (apvts, "drift",     p.drift);

    setParam (apvts, "attack",    p.attackMs);
    setParam (apvts, "decay",     p.decayMs);
    setParam (apvts, "sustain",   p.sustainDb);
    setParam (apvts, "release",   p.releaseSec);

    setParam (apvts, "rootnote",  (float) p.rootNote);
    setParam (apvts, "reverse",   p.reverse   ? 1.0f : 0.0f);
    setParam (apvts, "freeze",    p.freeze    ? 1.0f : 0.0f);
    setParam (apvts, "midigated", p.midiGated ? 1.0f : 0.0f);

    setParam (apvts, "align",      p.align);
    setParam (apvts, "cutoff",     p.cutoffHz);
    setParam (apvts, "resonance",  p.resonance);
    setParam (apvts, "filterenv",  p.filterEnv);
    setParam (apvts, "keytrack",   p.keyTrack);
    setParam (apvts, "reverbsize", p.spaceSize);
    setParam (apvts, "reverbmix",  p.spaceMix);
    setParam (apvts, "germinate",  p.germinate);
    setParam (apvts, "harmony",    p.harmony);
    setParam (apvts, "glide",      p.glideSt);

    // OUTPUT is deliberately left alone: it is the user's level trim, not
    // part of the sound, and resetting it on every preset change is hostile.
}

} // namespace sporalia
