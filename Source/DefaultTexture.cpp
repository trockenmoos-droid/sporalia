#include "DefaultTexture.h"
#include <cmath>

namespace sporalia
{

namespace
{
    constexpr double kSeconds = 8.0;

    /** Smooth bump centred on `centre`, `width` wide, over t in 0..1.
        Used to weight each layer across the texture so different read
        positions find different material. */
    inline float bump (float t, float centre, float width) noexcept
    {
        const float x = (t - centre) / width;
        return std::exp (-x * x);
    }

    /** One-pole lowpass, for shaping noise without pulling in a filter class. */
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

    juce::AudioBuffer<float> buf (2, len);
    buf.clear();

    // Fixed seed: the texture must be byte-identical every run, or a preset
    // that points at a position would find different material each session.
    juce::Random rng (0x50B1A11);

    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);

    // ---------------------------------------------------------------------
    // 1. Ground bed — low, slow, always present.
    //
    // Detuned pairs beating against each other give a bed that never quite
    // repeats, so grains taken from different places are not identical.
    // ---------------------------------------------------------------------
    {
        struct Partial { double hz, detune, amp; };
        const Partial parts[] = {
            {  55.0, 0.17, 0.50 },
            {  82.5, 0.23, 0.32 },
            { 110.0, 0.31, 0.22 },
            { 164.5, 0.41, 0.12 },
            { 221.0, 0.13, 0.08 },
        };

        for (const auto& p : parts)
        {
            // Slightly different detune per channel: the bed is wide rather
            // than a mono signal sitting dead centre.
            const double phL = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const double phR = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const double drift = 0.03 + rng.nextDouble() * 0.05;

            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / sr;
                const float  n = (float) (t / kSeconds);

                // slow wander in frequency, so partials swim against each other
                const double wob = std::sin (t * drift * juce::MathConstants<double>::twoPi) * p.detune;

                // the bed recedes a little where the brighter layers take over
                const float w = 0.55f + 0.45f * bump (n, 0.12f, 0.45f)
                                      + 0.25f * bump (n, 0.95f, 0.3f);

                L[i] += (float) (std::sin ((p.hz + wob) * t * juce::MathConstants<double>::twoPi + phL)
                                 * p.amp) * w;
                R[i] += (float) (std::sin ((p.hz - wob) * t * juce::MathConstants<double>::twoPi + phR)
                                 * p.amp) * w;
            }
        }

        // A breath of lowpassed noise under it all — stops the bed sounding
        // synthetic. Cascaded: a single pole is only 6 dB/oct and leaks hiss
        // across the whole spectrum, which washes the texture into a wall.
        OnePole lpL[3], lpR[3];
        for (int k = 0; k < 3; ++k)
        {
            lpL[k].setCutoff (260.0, sr);
            lpR[k].setCutoff (290.0, sr);
        }

        for (int i = 0; i < len; ++i)
        {
            const float n = (float) i / (float) len;
            const float w = 0.17f + 0.08f * std::sin (n * 7.0f);

            float a = (rng.nextFloat() - 0.5f) * 2.0f;
            float b = (rng.nextFloat() - 0.5f) * 2.0f;
            for (int k = 0; k < 3; ++k) { a = lpL[k] (a); b = lpR[k] (b); }

            L[i] += a * w;
            R[i] += b * w;
        }
    }

    // ---------------------------------------------------------------------
    // 2. Modal resonances — struck, inharmonic, wood-and-stone.
    //
    // Damped sines at inharmonic ratios. This is what gives the texture
    // pitch material worth transposing, which is what GERMINATE plays with.
    // ---------------------------------------------------------------------
    {
        // Inharmonic ratios: struck solids, not a harmonic series.
        const double ratios[] = { 1.0, 2.37, 3.91, 5.06, 7.42, 9.81 };
        const double roots[]  = { 174.6, 233.1, 261.6, 349.2, 392.0 };

        double tPos = 0.15;
        while (tPos < kSeconds)
        {
            const double root = roots[rng.nextInt (5)];
            const float  n    = (float) (tPos / kSeconds);

            // Strikes cluster in two zones; elsewhere they thin out.
            const float zone = bump (n, 0.28f, 0.18f) + 0.85f * bump (n, 0.68f, 0.2f);
            const float gain = (0.10f + rng.nextFloat() * 0.16f) * (0.3f + zone);

            const float pan = rng.nextFloat();
            const int   start = (int) (tPos * sr);

            for (int pi = 0; pi < 6; ++pi)
            {
                const double hz = root * ratios[pi];
                if (hz > sr * 0.45)
                    continue;

                // Higher partials die away faster, as they do on a real body.
                // Kept short: strikes land every few hundred ms, so long tails
                // stack into a continuous drone and the strike character is lost.
                const double decay = (0.30 + rng.nextDouble() * 0.55) / (1.0 + pi * 0.75);
                const double amp   = gain / (1.0 + pi * 1.3);
                const double ph    = rng.nextDouble() * juce::MathConstants<double>::twoPi;
                const int    dur   = juce::jmin (len - start, (int) (decay * 5.0 * sr));

                for (int k = 0; k < dur; ++k)
                {
                    const double tt = (double) k / sr;
                    const double env = std::exp (-tt / decay);
                    const float  v = (float) (std::sin (hz * tt * juce::MathConstants<double>::twoPi + ph)
                                              * env * amp);
                    L[start + k] += v * (1.0f - pan);
                    R[start + k] += v * pan;
                }
            }

            tPos += 0.22 + rng.nextDouble() * 0.6;
        }
    }

    // ---------------------------------------------------------------------
    // 3. Drips — short rising blips, the wet part of a moor.
    //
    // A real water drop sweeps UPWARD in pitch as the cavity closes, which
    // is the whole character of the sound; a flat blip reads as a synth tick.
    // ---------------------------------------------------------------------
    {
        double tPos = 0.4;
        while (tPos < kSeconds)
        {
            const float n = (float) (tPos / kSeconds);
            const float zone = bump (n, 0.5f, 0.26f) + 0.6f * bump (n, 0.88f, 0.16f);

            if (rng.nextFloat() < 0.25f + zone * 0.6f)
            {
                const double f0 = 700.0 + rng.nextDouble() * 1400.0;
                const double f1 = f0 * (1.7 + rng.nextDouble() * 1.3);   // rises
                const double decay = 0.035 + rng.nextDouble() * 0.07;
                const float  amp = (0.12f + rng.nextFloat() * 0.18f) * (0.35f + zone);
                const float  pan = rng.nextFloat();
                const int    start = (int) (tPos * sr);
                const int    dur = juce::jmin (len - start, (int) (decay * 5.0 * sr));

                double phase = 0.0;
                for (int k = 0; k < dur; ++k)
                {
                    const double tt = (double) k / sr;
                    // Approach the top asymptotically rather than ramping to
                    // it and stopping: a hard corner leaves a held tone on the
                    // tail, which reads as a synth blip rather than water.
                    const double sweep = 1.0 - std::exp (-tt / juce::jmax (1.0e-6, decay * 1.1));
                    const double hz = f0 + (f1 - f0) * sweep;
                    phase += hz / sr * juce::MathConstants<double>::twoPi;

                    const double env = std::exp (-tt / decay);
                    const float v = (float) (std::sin (phase) * env * amp);
                    L[start + k] += v * (1.0f - pan);
                    R[start + k] += v * pan;
                }
            }
            tPos += 0.09 + rng.nextDouble() * 0.3;
        }
    }

    // ---------------------------------------------------------------------
    // 4. Shimmer — faint high air, mostly toward the end.
    //
    // Gives the top octaves something to granulate, so BLOOM and small grain
    // sizes don't just pull up low rumble.
    // ---------------------------------------------------------------------
    {
        // Only a few tone voices, and each drifts: a bank of fixed sines
        // granulates into something distinctly electronic, because every
        // grain pulled from the top octaves finds the same steady pitch.
        for (int v = 0; v < 3; ++v)
        {
            const double hz = 2100.0 + rng.nextDouble() * 3400.0;
            const double rate = 0.11 + rng.nextDouble() * 0.3;
            const double ph = rng.nextDouble() * juce::MathConstants<double>::twoPi;
            const double wobRate = 0.05 + rng.nextDouble() * 0.13;
            const double wobDepth = hz * (0.012 + rng.nextDouble() * 0.03);
            const float  pan = rng.nextFloat();
            const float  amp = 0.010f + rng.nextFloat() * 0.016f;

            double phase = ph;
            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / sr;
                const float  n = (float) (t / kSeconds);

                const double f = hz + std::sin (t * wobRate * juce::MathConstants<double>::twoPi) * wobDepth;
                phase += f / sr * juce::MathConstants<double>::twoPi;

                const double trem = 0.5 + 0.5 * std::sin (t * rate * juce::MathConstants<double>::twoPi + ph);
                const float  w = (0.2f + 0.8f * bump (n, 0.82f, 0.3f)) * (float) trem;

                const float sv = (float) std::sin (phase) * amp * w;
                L[i] += sv * (1.0f - pan);
                R[i] += sv * pan;
            }
        }

        // Air: high broadband hiss, slowly breathing. This is what makes the
        // top end read as damp air rather than as oscillators.
        {
            OnePole loL[2], loR[2];
            for (int k = 0; k < 2; ++k)
            {
                loL[k].setCutoff (1600.0, sr);
                loR[k].setCutoff (1750.0, sr);
            }

            for (int i = 0; i < len; ++i)
            {
                const double t = (double) i / sr;
                const float  n = (float) (t / kSeconds);

                float a = (rng.nextFloat() - 0.5f) * 2.0f;
                float b = (rng.nextFloat() - 0.5f) * 2.0f;

                // highpass = signal minus its own lowpass
                float la = a, lb = b;
                for (int k = 0; k < 2; ++k) { la = loL[k] (la); lb = loR[k] (lb); }
                a -= la; b -= lb;

                const double breathe = 0.55 + 0.45 * std::sin (t * 0.21 * juce::MathConstants<double>::twoPi);
                const float w = (0.0065f + 0.0115f * bump (n, 0.8f, 0.34f)) * (float) breathe;

                L[i] += a * w;
                R[i] += b * w;
            }
        }
    }

    // ---------------------------------------------------------------------
    // Fade the very ends so the wrap point in the engine does not click,
    // then normalise to a predictable level.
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
