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
        { "spore kick",        "Drums",      0.08f, 0.35f, -14.0f, 0.88f,  30.f, 0.2f, 0.03f,0.05f,0.00f, 0.0f, 1.00f,0.00f,0.00f,   0.5f,  70.f, -60.f, 0.06f,  36, false, true,  true },
        { "wet thud",          "Drums",      0.15f, 0.50f,  -9.0f, 0.80f,  45.f, 0.4f, 0.06f,0.18f,0.15f, 0.0f, 1.00f,0.02f,0.00f,   1.0f, 110.f, -60.f, 0.12f,  38, false, true,  true },
        { "bark snap",         "Drums",      0.30f, 0.30f,   2.0f, 0.90f,  14.f, 1.2f, 0.12f,0.08f,0.10f, 0.0f, 1.00f,0.06f,0.00f,   0.5f,  50.f, -60.f, 0.09f,  40, false, true,  true },
        { "stone tap",         "Drums",      0.52f, 0.25f,   7.0f, 0.85f,   9.f, 0.6f, 0.08f,0.03f,0.05f, 0.0f, 1.00f,0.04f,0.00f,   0.5f,  35.f, -60.f, 0.05f,  42, false, true,  true },

        // ---- BASS: big grains, tight pitch, low scatter so it stays centred ----
        { "root bass",         "Bass",       0.10f, 1.20f, -12.0f, 0.92f, 120.f, 0.2f, 0.08f,0.50f,0.08f, 0.35f,1.00f,0.05f,0.03f,   4.0f, 300.f,  -2.0f, 0.25f,  36, false, false, true },
        { "mycelium sub",      "Bass",       0.06f, 0.90f, -19.0f, 0.95f, 180.f, 0.1f, 0.05f,0.60f,0.12f, 0.20f,1.00f,0.03f,0.00f,   8.0f, 400.f,  -1.0f, 0.35f,  36, false, false, true },
        { "damp growl",        "Bass",       0.22f, 1.00f, -10.0f, 0.86f,  70.f, 2.5f, 0.18f,0.30f,0.30f, 0.50f,1.00f,0.20f,0.05f,   3.0f, 250.f,  -4.0f, 0.30f,  38, false, false, true },
        { "peat walk",         "Bass",       0.13f, 0.80f, -14.0f, 0.84f,  55.f, 0.6f, 0.12f,0.22f,0.05f, 0.60f,1.00f,0.12f,0.02f,   2.0f, 180.f,  -8.0f, 0.20f,  36, false, false, true },

        // ---- PADS ----
        { "forest floor drift","Pads",       0.327f,7.34f,  -7.0f, 0.67f, 410.f,23.0f, 0.68f,0.73f,0.41f, 1.42f,0.63f,0.31f,0.00f,   8.0f, 326.f,   0.0f, 1.82f,  60, false, false, true },
        { "moss blanket",      "Pads",       0.78f, 6.00f,  -5.0f, 0.80f, 700.f, 7.0f, 0.85f,0.90f,0.45f, 0.60f,0.90f,0.40f,0.30f, 600.f,1200.f,  -3.0f, 3.00f,  60, false, false, true },
        { "canopy haze",       "Pads",       0.85f, 4.50f,   5.0f, 0.75f, 500.f,12.0f, 0.90f,0.85f,0.35f, 0.90f,0.85f,0.50f,0.45f, 900.f,1500.f,  -4.0f, 4.00f,  60, false, false, true },
        { "slow bloom",        "Pads",       0.45f, 5.50f,   0.0f, 0.72f, 620.f, 5.0f, 0.70f,0.95f,0.30f, 0.45f,0.90f,0.30f,0.20f,1400.f,2000.f,  -2.0f, 3.50f,  60, false, false, true },
        { "lichen wash",       "Pads",       0.60f, 5.00f,  -3.0f, 0.78f, 850.f, 9.0f, 0.80f,0.80f,0.50f, 0.30f,0.88f,0.35f,0.35f, 800.f,1800.f,  -3.0f, 5.00f,  60, false, false, true },

        // ---- KEYS: low pitch variance so the played note stays legible ----
        { "struck wood",       "Keys",       0.26f, 1.20f,   4.0f, 0.78f,  90.f, 2.0f, 0.35f,0.15f,0.12f, 0.40f,0.95f,0.20f,0.00f,   1.0f, 350.f, -20.0f, 0.80f,  60, false, false, true },
        { "hollow keys",       "Keys",       0.35f, 2.00f,   0.0f, 0.74f, 220.f, 1.2f, 0.30f,0.35f,0.25f, 0.60f,0.90f,0.18f,0.05f,   4.0f, 500.f, -12.0f, 1.20f,  60, false, false, true },
        { "glass bells",       "Keys",       0.30f, 1.50f,  12.0f, 0.70f, 180.f, 0.8f, 0.40f,0.25f,0.20f, 0.50f,0.90f,0.15f,0.00f,   2.0f, 700.f, -16.0f, 1.60f,  60, false, false, true },
        { "dew chime",         "Keys",       0.55f, 1.80f,  17.0f, 0.68f, 140.f, 1.5f, 0.50f,0.30f,0.30f, 0.70f,0.85f,0.25f,0.10f,   2.0f, 900.f, -18.0f, 2.20f,  60, false, false, true },

        // ---- PERCUSSION: tiny grains, heavy jitter, wide ----
        { "twig scatter",      "Percussion", 0.45f, 2.00f,   6.0f, 0.80f,  20.f,10.0f, 0.75f,0.06f,0.08f, 1.50f,1.00f,0.80f,0.10f,   1.0f, 120.f, -40.0f, 0.35f,  60, false, false, true },
        { "shell rattle",      "Percussion", 0.58f, 1.50f,  10.0f, 0.85f,  14.f, 7.0f, 0.65f,0.05f,0.05f, 2.00f,1.00f,0.90f,0.15f,   0.5f,  90.f, -45.0f, 0.25f,  60, false, false, true },
        { "drip pattern",      "Percussion", 0.52f, 2.50f,   0.0f, 0.62f,  60.f, 5.0f, 0.60f,0.12f,0.20f, 1.00f,0.95f,0.70f,0.20f,   1.0f, 200.f, -35.0f, 0.60f,  60, false, false, true },
        { "husk shaker",       "Percussion", 0.68f, 1.20f,  14.0f, 0.90f,  10.f,12.0f, 0.80f,0.04f,0.03f, 2.50f,1.00f,0.95f,0.25f,   0.5f,  70.f, -50.0f, 0.20f,  60, false, false, true },

        // ---- DRONES: ungated, so they run without MIDI ----
        { "deep humus",        "Drones",     0.08f, 3.00f, -17.0f, 0.85f, 900.f, 1.0f, 0.50f,0.90f,0.55f, 0.15f,0.80f,0.20f,0.15f,   8.0f, 326.f,   0.0f, 1.82f,  60, false, false, false },
        { "bog hum",           "Drones",     0.20f, 4.00f, -12.0f, 0.80f, 700.f, 3.0f, 0.60f,0.85f,0.60f, 0.25f,0.72f,0.30f,0.25f,   8.0f, 326.f,   0.0f, 1.82f,  60, false, false, false },
        { "cave breath",       "Drones",     0.60f, 5.00f,  -5.0f, 0.76f,1100.f, 6.0f, 0.75f,0.90f,0.50f, 0.12f,0.78f,0.35f,0.40f,   8.0f, 326.f,   0.0f, 1.82f,  60, false, false, false },
        { "endless moor",      "Drones",     0.40f, 8.00f,  -9.0f, 0.82f,1400.f, 4.0f, 0.70f,0.92f,0.65f, 0.08f,0.74f,0.25f,0.50f,   8.0f, 326.f,   0.0f, 1.82f,  60, false, false, false },

        // ---- FX ----
        { "spore cloud",       "FX",         0.50f, 4.00f,   0.0f, 0.90f,  60.f,28.0f, 0.95f,0.50f,0.45f, 1.80f,1.00f,0.85f,0.60f,  50.f, 800.f,  -8.0f, 2.50f,  60, false, false, true },
        { "reverse bloom",     "FX",         0.55f, 3.50f,  -2.0f, 0.78f, 450.f,14.0f, 0.85f,0.70f,0.50f, 1.20f,0.88f,0.50f,0.40f, 400.f,1500.f,  -5.0f, 3.00f,  60, true,  false, true },
        { "dissolve",          "FX",         0.70f, 3.00f,   7.0f, 0.72f, 300.f,20.0f, 0.90f,0.75f,0.75f, 0.50f,0.96f,0.60f,0.55f, 200.f,1200.f, -10.0f, 4.00f,  60, false, false, true },
        { "time moss",         "FX",         0.35f, 6.00f,  -4.0f, 0.68f, 800.f,10.0f, 0.80f,0.88f,0.70f, 0.05f,0.85f,0.40f,0.30f, 700.f,2000.f,  -4.0f, 5.00f,  60, false, false, true },
        { "granular rain",     "FX",         0.62f, 3.00f,   9.0f, 0.95f,  25.f,24.0f, 0.92f,0.10f,0.30f, 3.00f,0.95f,0.95f,0.50f,  10.f, 400.f, -14.0f, 1.20f,  60, false, false, true },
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
        && near ("midigated", p.midiGated ? 1.0f : 0.0f);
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

    // OUTPUT is deliberately left alone: it is the user's level trim, not
    // part of the sound, and resetting it on every preset change is hostile.
}

} // namespace sporalia
