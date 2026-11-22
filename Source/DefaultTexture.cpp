#include "DefaultTexture.h"
#include <cmath>

namespace sporalia
{

namespace
{
    constexpr double kSeconds = 8.0;

    /** Smooth bump centred on `centre`, `width` wide, over t in 0..1. */
    inline float bump (float t, float centre, float width) noexcept
    {
        const float x = (t - centre) / width;
        return std::exp (-x * x);
    }

    struct OnePole
    {
        float a = 0.0f, z = 0.0f;
        void setCutoff (double hz, double sr) noexcept
        {
            a = (float) std::exp (-juce::MathConstants<double>::twoPi * hz / sr);
        }
        inline float operator() (float x) noexcept
        {
            z = x * (1.0f - a) + z * a;
            return z;
        }
    };
}

juce::AudioBuffer<float> generateDefaultTexture()
{
    const double sr  = defaultTextureRate;
    const int    len = (int) (sr * kSeconds);
    const double f0  = defaultTextureHz;

    juce::AudioBuffer<float> buf (2, len);
    buf.clear();

    juce::Random rng (0x50B1A11);

    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);

    // ---------------------------------------------------------------------
    // 1. Harmonic core — the reason this plays in tune.
    //
    // A granular instrument inherits its pitch from its source. Built on an
    // inharmonic bed, transposing a grain never lands on the note that was
    // played; built on a harmonic series over one fundamental, it does.
    //
    // Each harmonic breathes on its own slow cycle and is detuned by a few
    // cents between channels, which keeps the tone alive without blurring
    // the pitch.
    // ---------------------------------------------------------------------
    {
        const int numHarmonics = 18;

        for (int h = 1; h <= numHarmonics; ++h)
        {
            const double hz = f0 * h;
            if (hz > sr * 0.45)
                break;

            // Gentle rolloff; odd harmonics a touch stronger for a reedy,
            // organic tone rather than a flat sawtooth.
            const double odd  = (h % 2 == 1) ? 1.25 : 0.85;
            const double base = odd / std::pow ((double) h, 1.25);

            // Each harmonic fades in and out on its own slow cycle, and the
            // upper ones are weighted toward the later part of the texture,
            // so sweeping POSITION changes timbre while the pitch holds.
            const double breathRate = 0.07 + rng.nextDouble() * 0.22;
            const double breathPh   = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const float  zone       = juce::jlimit (0.0f, 1.0f, (float) (h - 1) / 12.0f);

            // Width comes from phase, not from detuning. Detuned channels
            // beat against each other, and summed to mono that beating
            // becomes a few-Hz wobble on every held note. Identical
            // frequencies at different phases are wide and stay steady.
            const double hzL = hz;
            const double hzR = hz;

            const double phL = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const double phR = phL + 0.5 + rng.nextDouble() * 2.0;

            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / sr;
                const float  n = (float) (t / kSeconds);

                // Shallow: each harmonic drifting over a 20 dB range makes a
                // held note pulse. Enough to stay alive, not enough to wobble.
                const double breathe = 0.80 + 0.20 * std::sin (t * breathRate
                                          * juce::MathConstants<double>::twoPi + breathPh);

                // low harmonics everywhere; high harmonics mostly later on
                const float w = (float) base * (float) breathe
                              * (0.55f + 0.45f * (1.0f - zone + zone * bump (n, 0.72f, 0.33f) * 1.6f));

                L[i] += (float) std::sin (hzL * t * juce::MathConstants<double>::twoPi + phL) * w;
                R[i] += (float) std::sin (hzR * t * juce::MathConstants<double>::twoPi + phR) * w;
            }
        }
    }

    // ---------------------------------------------------------------------
    // 2. Sub reinforcement — an octave below, quiet, for body when grains
    //    are transposed down into bass territory.
    // ---------------------------------------------------------------------
    {
        const double hz = f0 * 0.5;
        const double ph = rng.nextDouble() * juce::MathConstants<double>::twoPi;

        for (int i = 0; i < len; ++i)
        {
            const double t = (double) i / sr;
            const float  n = (float) (t / kSeconds);
            const float  w = 0.33f * (0.7f + 0.3f * bump (n, 0.18f, 0.4f));
            const float  v = (float) std::sin (hz * t * juce::MathConstants<double>::twoPi + ph) * w;
            L[i] += v;
            R[i] += v;   // sub stays centred, for mono compatibility
        }
    }

    // ---------------------------------------------------------------------
    // 3. Air — breath noise tracking the tone, band-limited so it reads as
    //    bow or breath rather than hiss. Kept partly correlated between
    //    channels so a mono sum does not hollow out.
    // ---------------------------------------------------------------------
    {
        OnePole hpL[2], hpR[2], lpL, lpR;
        for (int k = 0; k < 2; ++k)
        {
            hpL[k].setCutoff (700.0, sr);
            hpR[k].setCutoff (760.0, sr);
        }
        lpL.setCutoff (5200.0, sr);
        lpR.setCutoff (5000.0, sr);

        for (int i = 0; i < len; ++i)
        {
            const double t = (double) i / sr;
            const float  n = (float) (t / kSeconds);

            const float common = (rng.nextFloat() - 0.5f) * 2.0f;
            float a = common * 0.6f + (rng.nextFloat() - 0.5f) * 0.8f;
            float b = common * 0.6f + (rng.nextFloat() - 0.5f) * 0.8f;

            float la = a, lb = b;
            for (int k = 0; k < 2; ++k) { la = hpL[k] (la); lb = hpR[k] (lb); }
            a = lpL (a - la);
            b = lpR (b - lb);

            const double breathe = 0.5 + 0.5 * std::sin (t * 0.19
                                      * juce::MathConstants<double>::twoPi);
            const float w = (0.05f + 0.07f * bump (n, 0.84f, 0.3f)) * (float) breathe;

            L[i] += a * w;
            R[i] += b * w;
        }
    }

    // ---------------------------------------------------------------------
    // 4. Tuned transients — the damp, struck character of the old texture,
    //    but on harmonics of the fundamental so they reinforce the pitch
    //    instead of fighting it.
    // ---------------------------------------------------------------------
    {
        const int partials[] = { 2, 3, 4, 6, 8, 9, 12 };

        double tPos = 0.2;
        while (tPos < kSeconds)
        {
            const float n = (float) (tPos / kSeconds);
            const float zone = bump (n, 0.34f, 0.22f) + 0.8f * bump (n, 0.62f, 0.2f);

            const int    pi = partials[rng.nextInt (7)];
            const double hz = f0 * pi;
            const double decay = 0.18 + rng.nextDouble() * 0.5;
            const float  amp = (0.07f + rng.nextFloat() * 0.10f) * (0.3f + zone);
            const float  pan = 0.35f + rng.nextFloat() * 0.30f;   // kept near centre
            const int    start = (int) (tPos * sr);
            const int    dur = juce::jmin (len - start, (int) (decay * 5.0 * sr));
            const double ph = rng.nextDouble() * juce::MathConstants<double>::twoPi;

            for (int k = 0; k < dur; ++k)
            {
                const double tt = (double) k / sr;
                const double env = std::exp (-tt / decay);
                const float v = (float) (std::sin (hz * tt * juce::MathConstants<double>::twoPi + ph)
                                         * env * amp);
                L[start + k] += v * (1.0f - pan);
                R[start + k] += v * pan;
            }

            tPos += 0.25 + rng.nextDouble() * 0.6;
        }
    }

    // ---------------------------------------------------------------------
    // Fade the ends so the engine's wrap point does not click, then
    // normalise.
    // ---------------------------------------------------------------------
    const int fade = (int) (sr * 0.05);
    for (int i = 0; i < fade; ++i)
    {
        const float g = (float) i / (float) fade;
        L[i] *= g;  R[i] *= g;
        L[len - 1 - i] *= g;  R[len - 1 - i] *= g;
    }

    const float peak = juce::jmax (buf.getMagnitude (0, 0, len), buf.getMagnitude (1, 0, len));
    if (peak > 0.0001f)
        buf.applyGain (0.89f / peak);

    return buf;
}

} // namespace sporalia
