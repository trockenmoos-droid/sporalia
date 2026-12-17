// Offline render test: proves the instrument actually sounds, that notes
// gate properly, and that nothing blows up under rapid parameter changes.
// Build with -DSPORALIA_BUILD_TESTS=ON, run: SporaliaRender <outdir>

#include "../Source/PluginProcessor.h"
#include "../Source/DefaultTexture.h"
#include "../Source/Presets.h"
#include "../Source/UserPresets.h"
#include <cmath>
#include <cstdio>

static juce::File writeTestSample (const juce::File& dir)
{
    // A 3-second evolving source: drifting partials plus filtered noise, so
    // grains have something with spectral movement to chew on.
    const double sr = 48000.0;
    const int len = (int) (sr * 3.0);
    juce::AudioBuffer<float> buf (2, len);
    juce::Random rng (1234);

    for (int i = 0; i < len; ++i)
    {
        const double t = (double) i / sr;
        double v = 0.0;
        for (int h = 1; h <= 6; ++h)
            v += std::sin (juce::MathConstants<double>::twoPi * (110.0 * h + 3.0 * std::sin (t * 0.3 * h)) * t)
                 / (double) (h * h);
        v = v * 0.35 + (rng.nextDouble() - 0.5) * 0.08;
        v *= 0.5 + 0.5 * std::sin (t * 1.7);

        buf.setSample (0, i, (float) v);
        buf.setSample (1, i, (float) (v * 0.9));
    }

    auto file = dir.getChildFile ("source.wav");
    file.deleteFile();
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::FileOutputStream> os (file.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (buf, 0, len); }
    return file;
}

struct Stats { float peak = 0.0f, rms = 0.0f; bool bad = false; };

/** Spectral centroid in Hz. Robust where a bare RMS comparison is not:
    it reports where the energy sits, not how much of it there is. */
static float spectralCentroid (const juce::AudioBuffer<float>& b, double sr,
                               double from, double to)
{
    const int a = juce::jlimit (0, b.getNumSamples() - 1, (int) (sr * from));
    const int z = juce::jlimit (a + 1, b.getNumSamples(), (int) (sr * to));
    const int n = z - a;
    if (n < 4096) return 0.0f;

    const int order = juce::jmin (15, (int) std::floor (std::log2 ((double) n)));
    const int fftSize = 1 << order;

    std::vector<float> fd ((size_t) fftSize * 2, 0.0f);
    for (int i = 0; i < fftSize; ++i)
        fd[(size_t) i] = 0.5f * (b.getSample (0, a + i) + b.getSample (1, a + i))
                       * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / fftSize));

    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (fd.data());

    double num = 0.0, den = 0.0;
    for (int k = 1; k < fftSize / 2; ++k)
    {
        const double hz = (double) k * sr / fftSize;
        const double m = fd[(size_t) k];
        num += hz * m;
        den += m;
    }
    return den > 0.0 ? (float) (num / den) : 0.0f;
}

static Stats analyse (const juce::AudioBuffer<float>& b)
{
    Stats s;
    double sum = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (ch, i);
            if (std::isnan (v) || std::isinf (v)) s.bad = true;
            s.peak = juce::jmax (s.peak, std::abs (v));
            sum += (double) v * v;
        }
    s.rms = (float) std::sqrt (sum / juce::jmax (1, b.getNumChannels() * b.getNumSamples()));
    return s;
}

/** Renders `seconds` of audio, calling `midiFor` to fill each block's MIDI. */
static juce::AudioBuffer<float> render (SporaliaProcessor& p, double sr, int blockSize,
                                        double seconds,
                                        std::function<void (juce::MidiBuffer&, int blockStart)> midiFor)
{
    const int total = (int) (sr * seconds);
    juce::AudioBuffer<float> out (2, total);
    out.clear();

    juce::AudioBuffer<float> block (2, blockSize);

    for (int pos = 0; pos < total; pos += blockSize)
    {
        const int n = juce::jmin (blockSize, total - pos);
        block.setSize (2, n, false, false, true);
        block.clear();

        juce::MidiBuffer midi;
        if (midiFor) midiFor (midi, pos);

        p.processBlock (block, midi);

        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, block, ch, 0, n);
    }
    return out;
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (os.get(), sr, 2, 24, {}, 0));
    if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const juce::File outDir (argc > 1 ? juce::String (argv[1])
                                      : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    const double sr = 48000.0;
    const int blockSize = 512;
    int failures = 0;

    auto check = [&failures] (bool ok, const char* what)
    {
        std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
        if (! ok) ++failures;
    };

    SporaliaProcessor proc;
    proc.prepareToPlay (sr, blockSize);

    // --- 0. the generated startup texture --------------------------------
    {
        auto tex = sporalia::generateDefaultTexture();
        auto s = analyse (tex);
        std::printf ("0. default tex   %.2f s  peak %.3f  rms %.4f\n",
                     tex.getNumSamples() / sporalia::defaultTextureRate, s.peak, s.rms);
        check (! s.bad, "texture has no NaN/Inf");
        check (s.peak > 0.5f && s.peak <= 1.0f, "texture is normalised");
        check (s.rms > 0.03f, "texture has real content");

        // Determinism: a preset pointing at a position must find the same
        // material next session.
        auto tex2 = sporalia::generateDefaultTexture();
        bool identical = tex.getNumSamples() == tex2.getNumSamples();
        if (identical)
            for (int i = 0; i < tex.getNumSamples(); i += 97)
                if (tex.getSample (0, i) != tex2.getSample (0, i)) { identical = false; break; }
        check (identical, "texture is deterministic");

        // Stereo decorrelation: grains need distinct channels for SCATTER.
        double num = 0.0, dl = 0.0, dr = 0.0;
        for (int i = 0; i < tex.getNumSamples(); ++i)
        {
            const double a = tex.getSample (0, i), b = tex.getSample (1, i);
            num += a * b; dl += a * a; dr += b * b;
        }
        const double corr = num / std::sqrt (juce::jmax (1.0e-9, dl * dr));
        std::printf ("   L/R correlation %.3f\n", corr);
        check (corr < 0.95, "channels are decorrelated (stereo width)");

        writeWav (outDir.getChildFile ("texture.wav"), tex, sporalia::defaultTextureRate);
    }

    // --- 0a. POSITION sweep: does the texture actually vary? --------------
    {
        SporaliaProcessor sw;
        sw.prepareToPlay (sr, blockSize);
        if (auto* g = sw.apvts.getParameter ("midigated")) g->setValueNotifyingHost (0.0f);
        if (auto* l = sw.apvts.getParameter ("length"))    l->setValueNotifyingHost (0.12f);
        if (auto* m = sw.apvts.getParameter ("mix"))       m->setValueNotifyingHost (1.0f);

        juce::AudioBuffer<float> all (2, (int) (sr * 8.0));
        all.clear();
        juce::AudioBuffer<float> blk (2, blockSize);

        for (int pos = 0; pos + blockSize < all.getNumSamples(); pos += blockSize)
        {
            const float p01 = (float) pos / (float) all.getNumSamples();
            if (auto* pp = sw.apvts.getParameter ("position")) pp->setValueNotifyingHost (p01);

            blk.clear();
            juce::MidiBuffer mb;
            sw.processBlock (blk, mb);
            for (int ch = 0; ch < 2; ++ch)
                all.copyFrom (ch, pos, blk, ch, 0, blockSize);
        }
        auto s = analyse (all);
        std::printf ("0a. position sweep  peak %.3f  rms %.4f\n", s.peak, s.rms);
        check (! s.bad, "position sweep is stable");
        writeWav (outDir.getChildFile ("sweep.wav"), all, sr);
    }

    // --- 0b. what a user hears on load, factory settings ------------------
    {
        SporaliaProcessor fresh;
        fresh.prepareToPlay (sr, blockSize);
        check (fresh.isUsingDefaultTexture(), "texture loads at construction");

        auto b = render (fresh, sr, blockSize, 6.0, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0)
                for (int n : { 48, 55, 62 })
                    m.addEvent (juce::MidiMessage::noteOn (1, n, 0.85f), 0);
        });
        auto s = analyse (b);
        std::printf ("0b. out of box   peak %.3f  rms %.4f\n", s.peak, s.rms);
        check (! s.bad, "no NaN/Inf out of the box");
        check (s.rms > 0.02f, "sounds immediately on first open");
        writeWav (outDir.getChildFile ("outofbox.wav"), b, sr);
    }

    const auto sample = writeTestSample (outDir);
    std::printf ("Source sample: %s\n", sample.getFullPathName().toRawUTF8());
    check (proc.loadSampleFile (sample), "sample loads");

    // --- 1. silent with no notes held ------------------------------------
    {
        auto b = render (proc, sr, blockSize, 1.0, nullptr);
        auto s = analyse (b);
        std::printf ("1. no notes      peak %.4f  rms %.5f\n", s.peak, s.rms);
        check (! s.bad, "no NaN/Inf");
        check (s.peak < 0.001f, "silent when nothing is held");
    }

    // --- 2. a single held note sounds, then releases ----------------------
    {
        auto b = render (proc, sr, blockSize, 4.0, [sr] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0)
                m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
            else if (pos <= (int) (sr * 2.0) && pos + 512 > (int) (sr * 2.0))
                m.addEvent (juce::MidiMessage::noteOff (1, 60), (int) (sr * 2.0) - pos);
        });

        auto s = analyse (b);
        const int tailStart = (int) (sr * 3.6);
        juce::AudioBuffer<float> tail (2, b.getNumSamples() - tailStart);
        for (int ch = 0; ch < 2; ++ch)
            tail.copyFrom (ch, 0, b, ch, tailStart, tail.getNumSamples());
        auto ts = analyse (tail);

        std::printf ("2. one note      peak %.4f  rms %.5f   tail rms %.6f\n", s.peak, s.rms, ts.rms);
        check (! s.bad, "no NaN/Inf");
        check (s.rms > 0.01f, "note produces audible output");
        check (s.peak <= 1.0f, "stays within full scale (limiter holds)");
        check (ts.rms < s.rms * 0.25f, "decays after note-off (release works)");
        writeWav (outDir.getChildFile ("note.wav"), b, sr);
    }

    // --- 3. polyphony: a chord is louder but not N times louder -----------
    {
        auto one = render (proc, sr, blockSize, 2.0, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
        });
        proc.reset();

        auto chord = render (proc, sr, blockSize, 2.0, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0)
                for (int n : { 48, 55, 60, 64, 67, 72 })
                    m.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);
        });
        proc.reset();

        auto s1 = analyse (one), sc = analyse (chord);
        const float ratio = sc.rms / juce::jmax (1.0e-6f, s1.rms);
        std::printf ("3. 6-note chord  rms %.5f vs one-note %.5f  (x%.2f)\n", sc.rms, s1.rms, ratio);
        check (! sc.bad, "no NaN/Inf");
        check (sc.rms > s1.rms, "chord is louder than one note");
        check (ratio < 3.0f, "voice-count normalisation holds it under 3x");
        writeWav (outDir.getChildFile ("chord.wav"), chord, sr);
    }

    // --- 4. voice stealing: more notes than voices ------------------------
    {
        juce::Random rng (7);
        auto b = render (proc, sr, blockSize, 4.0, [&rng] (juce::MidiBuffer& m, int pos)
        {
            if (pos % 2048 == 0)
            {
                m.addEvent (juce::MidiMessage::noteOn (1, 36 + rng.nextInt (60), 0.8f), 0);
                if (rng.nextFloat() < 0.3f)
                    m.addEvent (juce::MidiMessage::noteOff (1, 36 + rng.nextInt (60)), 1);
            }
        });
        auto s = analyse (b);
        std::printf ("4. voice steal   peak %.4f  rms %.5f\n", s.peak, s.rms);
        check (! s.bad, "no NaN/Inf under voice stealing");
        check (s.peak <= 1.0f, "no runaway level");
        proc.reset();
    }

    // --- 5. parameter thrash while playing --------------------------------
    {
        juce::Random rng (99);
        auto& apvts = proc.apvts;
        juce::StringArray ids { "density", "size", "pitchvar", "scatter", "shape",
                                "feedback", "stretch", "mix", "jitter", "drift",
                                "position", "length", "attack", "release" };

        const int total = (int) (sr * 4.0);
        juce::AudioBuffer<float> block (2, blockSize);
        Stats worst;

        for (int pos = 0; pos < total; pos += blockSize)
        {
            for (int k = 0; k < 3; ++k)
                if (auto* prm = apvts.getParameter (ids[rng.nextInt (ids.size())]))
                    prm->setValueNotifyingHost (rng.nextFloat());

            block.clear();
            juce::MidiBuffer midi;
            if (pos == 0)
                for (int n : { 52, 59, 64 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);

            proc.processBlock (block, midi);
            auto s = analyse (block);
            worst.peak = juce::jmax (worst.peak, s.peak);
            worst.bad = worst.bad || s.bad;
        }
        std::printf ("5. param thrash  peak %.4f\n", worst.peak);
        check (! worst.bad, "no NaN/Inf under random parameter changes");
        check (worst.peak <= 1.0f, "limiter holds under parameter thrash");
    }

    // --- 6. drone mode still works ----------------------------------------
    {
        proc.reset();
        if (auto* g = proc.apvts.getParameter ("midigated"))
            g->setValueNotifyingHost (0.0f);

        auto b = render (proc, sr, blockSize, 2.0, nullptr);
        auto s = analyse (b);
        std::printf ("6. drone mode    peak %.4f  rms %.5f\n", s.peak, s.rms);
        check (! s.bad, "no NaN/Inf");
        check (s.rms > 0.005f, "drone sounds with no MIDI");
        writeWav (outDir.getChildFile ("drone.wav"), b, sr);
    }

    // --- 6b. factory preset audit ----------------------------------------
    //
    // Every preset is rendered and measured. A preset table compiles whatever
    // numbers are in it; only rendering says whether the sounds work.
    {
        std::printf ("\n--- factory presets ---\n");
        std::printf ("%-20s %-11s %7s %8s %8s  %s\n",
                     "name", "category", "peak", "level", "tail", "notes");

        const auto& bank = sporalia::factoryPresets();
        std::vector<float> sustained, hits;
        int quiet = 0, loud = 0, badTail = 0, leaky = 0;

        for (size_t i = 0; i < bank.size(); ++i)
        {
            const auto& pr = bank[i];

            SporaliaProcessor pp;
            pp.prepareToPlay (sr, blockSize);
            pp.setCurrentProgram ((int) i);

            const bool gated = pr.midiGated;

            float idlePeak = 0.0f;
            if (gated)
            {
                auto idle = render (pp, sr, blockSize, 0.5, nullptr);
                idlePeak = analyse (idle).peak;
            }

            // Hold for 3.5 s, then tail. Measured over one second the level
            // of a grain cloud varies by about 3 dB from run to run purely
            // from grain scheduling, which is enough to make a comparison
            // between presets meaningless; a longer window averages that out.
            const int offAt = (int) (sr * 3.5);
            auto b = render (pp, sr, blockSize, 6.5, [gated, &pr, offAt] (juce::MidiBuffer& m, int pos)
            {
                if (! gated) return;
                if (pos == 0)
                    m.addEvent (juce::MidiMessage::noteOn (1, pr.rootNote, 0.9f), 0);
                else if (pos <= offAt && pos + 512 > offAt)
                    m.addEvent (juce::MidiMessage::noteOff (1, pr.rootNote), offAt - pos);
            });

            auto st = analyse (b);

            auto windowRms = [&b] (double sr2, double from, double to)
            {
                const int a = juce::jlimit (0, b.getNumSamples() - 1, (int) (sr2 * from));
                const int z = juce::jlimit (a + 1, b.getNumSamples(), (int) (sr2 * to));
                juce::AudioBuffer<float> w (2, z - a);
                for (int ch = 0; ch < 2; ++ch)
                    w.copyFrom (ch, 0, b, ch, a, z - a);
                return analyse (w).rms;
            };

            const juce::String cat (pr.category);

            // Judge a preset by how it is built, not by its category name.
            // A sound with a sustain pedestal lives at its sustain level, so
            // that is what to measure; one that decays is as loud as its
            // attack, and measuring it a second later just reports the decay.
            const bool decays = pr.sustainDb < -10.0f;

            // Sustained sounds are judged on level while the note is held;
            // one-shots on peak, since their RMS is mostly the silence after.
            const float body = windowRms (sr, 1.0, 3.5);
            const float tail = windowRms (sr, 5.5, 6.5);
            const float ratio = tail / juce::jmax (1.0e-6f, windowRms (sr, 0.0, 0.5));

            juce::String notes;
            if (st.bad)                       notes += "NaN! ";
            if (st.peak < 0.02f)            { notes += "SILENT "; ++quiet; }
            if (st.peak >= 0.999f)          { notes += "pinned "; ++loud; }
            if (gated && idlePeak > 0.002f) { notes += "LEAKS "; ++leaky; }
            if (cat == "Drums" && ratio > 0.12f) { notes += "RINGS "; ++badTail; }

            if (decays) hits.push_back (st.peak);
            else if (st.peak >= 0.02f) sustained.push_back (body);

            std::printf ("%-20s %-11s %7.3f %8.4f %8.3f  %s\n",
                         pr.name, pr.category, st.peak, decays ? st.peak : body,
                         ratio, notes.toRawUTF8());

            check (! st.bad, (juce::String (pr.name) + ": finite").toRawUTF8());
        }

        auto spreadDb = [] (std::vector<float> v)
        {
            if (v.size() < 2) return 0.0f;
            std::sort (v.begin(), v.end());
            return 20.0f * std::log10 (v.back() / juce::jmax (1.0e-6f, v.front()));
        };

        const float susSpread = spreadDb (sustained);
        const float hitSpread = spreadDb (hits);
        std::printf ("\nsustaining presets %.1f dB spread (by sustain level)\n"
                     "decaying presets   %.1f dB spread (by peak)\n",
                     susSpread, hitSpread);

        check (quiet == 0,   "no silent presets");
        check (leaky == 0,   "no gated preset leaks before note-on");
        check (badTail == 0, "drum presets are percussive");
        check (loud == 0,    "no preset pinned against the limiter");
        check (susSpread < 14.0f, "sustaining presets within 14 dB of each other");
        check (hitSpread < 14.0f, "decaying presets within 14 dB of each other");
    }

    // --- 6b2. why do repeated frozen hits differ? ------------------------
    {
        std::printf ("\n--- frozen hit consistency (spore kick) ---\n");
        const auto& bank = sporalia::factoryPresets();
        int idx = -1;
        for (size_t i = 0; i < bank.size(); ++i)
            if (juce::String (bank[i].name) == "spore kick") { idx = (int) i; break; }

        if (idx >= 0)
        {
            SporaliaProcessor pp;
            pp.prepareToPlay (sr, blockSize);
            pp.setCurrentProgram (idx);
            const int root = bank[(size_t) idx].rootNote;

            // Same note, same velocity, repeated. Any variation is the
            // engine's own randomness, not the pattern.
            std::vector<float> peaks;
            for (int rep = 0; rep < 8; ++rep)
            {
                auto b = render (pp, sr, blockSize, 0.4, [root] (juce::MidiBuffer& m, int pos)
                {
                    if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, root, 0.9f), 0);
                    if (pos <= 9600 && pos + 512 > 9600)
                        m.addEvent (juce::MidiMessage::noteOff (1, root), 9600 - pos);
                });
                peaks.push_back (analyse (b).peak);
            }

            float lo = peaks[0], hi = peaks[0];
            for (auto v : peaks) { lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
            std::printf ("   peaks:");
            for (auto v : peaks) std::printf (" %.3f", v);
            std::printf ("\n   variation %.1f dB\n", 20.0f * std::log10 (hi / juce::jmax (1.0e-6f, lo)));

            check (20.0f * std::log10 (hi / juce::jmax (1.0e-6f, lo)) < 3.0f,
                   "repeated frozen hits are consistent within 3 dB");
        }
    }

    // --- 6c. one audible demo per category -------------------------------
    {
        struct Demo { const char* preset; const char* file; };
        const Demo demos[] = {
            { "spore kick",   "demo-drums" },
            { "root bass",    "demo-bass" },
            { "moss blanket", "demo-pads" },
            { "glass bells",  "demo-keys" },
            { "twig scatter", "demo-percussion" },
            { "bog hum",      "demo-drones" },
            { "reverse bloom","demo-fx" },
        };

        const auto& bank = sporalia::factoryPresets();

        for (const auto& d : demos)
        {
            int idx = -1;
            for (size_t i = 0; i < bank.size(); ++i)
                if (juce::String (bank[i].name) == d.preset) { idx = (int) i; break; }
            if (idx < 0) continue;

            const auto& pr = bank[(size_t) idx];
            SporaliaProcessor pp;
            pp.prepareToPlay (sr, blockSize);
            pp.setCurrentProgram (idx);

            const juce::String cat (pr.category);
            const bool rhythmic = (cat == "Drums" || cat == "Percussion");
            const int root = pr.rootNote;

            auto b = render (pp, sr, blockSize, 8.0,
                             [&pr, rhythmic, root, sr] (juce::MidiBuffer& m, int pos)
            {
                if (! pr.midiGated) return;

                const double beat = sr * 0.4;   // 150 bpm
                static const int scale[] = { 0, 3, 5, 7, 10, 12 };

                // One note number per step, computed once, so the note-off
                // always refers to the note that was actually started.
                auto noteFor = [rhythmic, root] (int k)
                {
                    return rhythmic ? root + (k % 4 == 0 ? 0 : (k % 3))
                                    : root + scale[(k / 3) % 6];
                };

                for (int k = 0; k < 20; ++k)
                {
                    const int on  = (int) (k * beat);
                    const int off = on + (int) (rhythmic ? beat * 0.5 : beat * 2.6);
                    const int n   = noteFor (k);

                    if (on >= pos && on < pos + 512)
                        m.addEvent (juce::MidiMessage::noteOn (1, n, 0.85f), on - pos);

                    if (off >= pos && off < pos + 512)
                        m.addEvent (juce::MidiMessage::noteOff (1, n), off - pos);
                }
            });

            writeWav (outDir.getChildFile (juce::String (d.file) + ".wav"), b, sr);

            // First hit in isolation, for comparison with the pattern as a
            // whole: if they differ, the pattern itself is the problem.
            juce::AudioBuffer<float> firstHit (2, (int) (sr * 0.3));
            for (int ch = 0; ch < 2; ++ch)
                firstHit.copyFrom (ch, 0, b, ch, 0, firstHit.getNumSamples());

            std::printf ("   wrote %-16s %-14s whole %.3f   first hit %.3f\n",
                         d.file, d.preset, analyse (b).peak, analyse (firstHit).peak);
        }
    }

    // --- 6d. does it play in tune? ----------------------------------------
    {
        const auto& bank = sporalia::factoryPresets();
        int idx = -1;
        for (size_t i = 0; i < bank.size(); ++i)
            if (juce::String (bank[i].name) == "hollow keys") { idx = (int) i; break; }

        if (idx >= 0)
        {
            for (int note : { 48, 55, 60, 64, 67 })
            {
                SporaliaProcessor pp;
                pp.prepareToPlay (sr, blockSize);
                pp.setCurrentProgram (idx);

                auto b = render (pp, sr, blockSize, 2.5, [note] (juce::MidiBuffer& m, int pos)
                {
                    if (pos == 0)
                        m.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), 0);
                });
                writeWav (outDir.getChildFile ("pitch-" + juce::String (note) + ".wav"), b, sr);
            }
            std::printf ("   wrote pitch test renders\n");
        }
    }

    // --- 6e. do the three new controls actually do what they claim? -------
    {
        std::printf ("\n--- germinate / harmony / glide ---\n");

        auto renderWith = [&] (std::function<void (SporaliaProcessor&)> setup,
                               const char* file, double seconds = 3.0)
        {
            SporaliaProcessor pp;
            pp.prepareToPlay (sr, blockSize);
            // A clean tonal starting point, not a preset.
            if (auto* q = pp.apvts.getParameter ("midigated")) q->setValueNotifyingHost (1.0f);
            setup (pp);

            auto b = render (pp, sr, blockSize, seconds, [] (juce::MidiBuffer& m, int pos)
            {
                if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
            });
            writeWav (outDir.getChildFile (juce::String (file) + ".wav"), b, sr);
            return analyse (b);
        };

        auto setPct = [] (SporaliaProcessor& pp, const char* id, float v)
        {
            if (auto* q = pp.apvts.getParameter (id))
                q->setValueNotifyingHost (q->convertTo0to1 (v));
        };

        // A pure sine source isolates the pitch distribution: every grain
        // contributes exactly one partial, so the spectrum IS the histogram
        // of grain pitches. With the harmonic texture each grain brings its
        // own overtone series and the two cases are not distinguishable.
        {
            const double f0 = sporalia::defaultTextureHz;
            const int sl = (int) (sporalia::defaultTextureRate * 2.0);
            juce::AudioBuffer<float> sine (2, sl);
            for (int i = 0; i < sl; ++i)
            {
                const double t = (double) i / sporalia::defaultTextureRate;
                const float v = (float) (std::sin (f0 * t * juce::MathConstants<double>::twoPi) * 0.8);
                sine.setSample (0, i, v);
                sine.setSample (1, i, v);
            }
            auto sf = outDir.getChildFile ("sine-source.wav");
            writeWav (sf, sine, sporalia::defaultTextureRate);

            // Fraction of spectral energy landing within 35 cents of a
            // consonant interval. With a sine source this is a direct read
            // of where the grain pitches went.
            auto consonantFraction = [sr] (const juce::AudioBuffer<float>& b)
            {
                const int a = (int) (sr * 0.5), z = (int) (sr * 2.5);
                const int n = juce::jmin (z, b.getNumSamples()) - a;
                if (n < 2048) return 0.0f;

                std::vector<float> win ((size_t) n);
                for (int i = 0; i < n; ++i)
                    win[(size_t) i] = 0.5f * (b.getSample (0, a + i) + b.getSample (1, a + i))
                                    * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / n));

                const int order = (int) std::floor (std::log2 ((double) n));
                const int fftSize = 1 << order;
                juce::dsp::FFT fft (order);
                std::vector<float> fd ((size_t) fftSize * 2, 0.0f);
                std::copy (win.begin(), win.begin() + fftSize, fd.begin());
                fft.performFrequencyOnlyForwardTransform (fd.data());

                static constexpr float iv[] = { -24.0f, -19.02f, -12.0f, -7.0f, -5.0f, 0.0f,
                                                 4.0f, 7.0f, 12.0f, 16.0f, 19.02f, 24.0f,
                                                 27.86f, 31.02f };
                const double root = sporalia::defaultTextureHz;
                double onTune = 0.0, total = 0.0;

                for (int k = 1; k < fftSize / 2; ++k)
                {
                    const double hz = (double) k * sr / fftSize;
                    if (hz < 30.0 || hz > 3000.0) continue;

                    const double e = (double) fd[(size_t) k] * fd[(size_t) k];
                    total += e;

                    const double cents = 1200.0 * std::log2 (hz / root);
                    double best = 1.0e9;
                    for (const float v : iv) best = juce::jmin (best, std::abs (cents - v));
                    if (best < 35.0) onTune += e;
                }
                return total > 0.0 ? (float) (onTune / total) : 0.0f;
            };

            float frac[2] = { 0.0f, 0.0f };
            // Six seeds, not three: the consonant fraction of a single render
            // varies enough that a 2x threshold trips on noise alone, and a
            // release should not depend on which way the dice fell.
            const int hreps = 6;

            for (int mode = 0; mode < 2; ++mode)
              for (int hr = 0; hr < hreps; ++hr)
              {
                SporaliaProcessor pp;
                pp.prepareToPlay (sr, blockSize);
                pp.loadSampleFile (sf);
                setPct (pp, "pitchvar", 12.0f);
                setPct (pp, "harmony", mode == 0 ? 0.0f : 1.0f);
                setPct (pp, "density", 0.9f);
                setPct (pp, "size", 220.0f);
                setPct (pp, "reverbmix", 0.0f);

                auto b = render (pp, sr, blockSize, 3.0, [] (juce::MidiBuffer& m, int pos)
                {
                    if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
                });
                writeWav (outDir.getChildFile (mode == 0 ? "sine-harm-off.wav"
                                                         : "sine-harm-on.wav"), b, sr);
                frac[mode] += consonantFraction (b) / hreps;
              }

            std::printf ("   harmony 0: %.1f %% on consonant intervals\n", frac[0] * 100.0f);
            std::printf ("   harmony 1: %.1f %% on consonant intervals\n", frac[1] * 100.0f);
            check (frac[1] > frac[0] * 2.0f,
                   "HARMONY puts a wide pitch spread onto consonant intervals");
        }

        // HARMONY: the claim is that a wide PITCH VAR stays in tune.
        auto smear = renderWith ([&] (SporaliaProcessor& pp)
        {
            setPct (pp, "pitchvar", 12.0f);
            setPct (pp, "harmony", 0.0f);
        }, "harmony-off");

        auto snapped = renderWith ([&] (SporaliaProcessor& pp)
        {
            setPct (pp, "pitchvar", 12.0f);
            setPct (pp, "harmony", 1.0f);
        }, "harmony-on");

        std::printf ("   harmony off  peak %.3f  rms %.4f\n", smear.peak, smear.rms);
        std::printf ("   harmony on   peak %.3f  rms %.4f\n", snapped.peak, snapped.rms);
        check (! smear.bad && ! snapped.bad, "harmony renders are finite");

        // GERMINATE: descendants step upward, so the claim is about where
        // the energy sits, not how much there is. A bare RMS comparison
        // between two random renders is inside the run-to-run noise.
        {
            float cenOff = 0.0f, cenOn = 0.0f;
            bool  bad = false;
            float worstPeak = 0.0f;
            const int reps = 3;

            for (int rep2 = 0; rep2 < reps; ++rep2)
            {
                SporaliaProcessor a2, b2;
                a2.prepareToPlay (sr, blockSize);
                b2.prepareToPlay (sr, blockSize);
                setPct (a2, "germinate", 0.0f);
                setPct (b2, "germinate", 1.0f);
                setPct (b2, "harmony",   1.0f);

                auto midi = [] (juce::MidiBuffer& m, int pos)
                {
                    if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
                };

                auto ra = render (a2, sr, blockSize, 4.0, midi);
                auto rb = render (b2, sr, blockSize, 4.0, midi);

                cenOff += spectralCentroid (ra, sr, 0.5, 3.5) / reps;
                cenOn  += spectralCentroid (rb, sr, 0.5, 3.5) / reps;

                const auto sb = analyse (rb);
                bad = bad || sb.bad;
                worstPeak = juce::jmax (worstPeak, sb.peak);

                if (rep2 == 0)
                {
                    writeWav (outDir.getChildFile ("germinate-off.wav"), ra, sr);
                    writeWav (outDir.getChildFile ("germinate-on.wav"),  rb, sr);
                }
            }

            std::printf ("   germinate off centroid %6.0f Hz\n", cenOff);
            std::printf ("   germinate on  centroid %6.0f Hz  (peak %.3f)\n", cenOn, worstPeak);
            check (! bad, "propagation stays finite");
            check (worstPeak <= 1.0f, "propagation does not run away");
            check (cenOn > cenOff * 1.08f, "propagation opens the cloud upward");
        }

        // GLIDE: each grain should sweep, so the spectrum must move.
        auto glided = renderWith ([&] (SporaliaProcessor& pp)
        {
            setPct (pp, "glide", 12.0f);
            setPct (pp, "size", 300.0f);
        }, "glide-up", 3.0);
        std::printf ("   glide +12 st  peak %.3f  rms %.4f\n", glided.peak, glided.rms);
        check (! glided.bad && glided.rms > 0.004f, "glide renders and sounds");
    }

    // --- 6f. a session state carries the user's sample --------------------
    {
        SporaliaProcessor saver;
        saver.prepareToPlay (sr, blockSize);
        check (saver.loadSampleFile (sample), "state: sample loads into the saving instance");

        // A read position well away from the default, so that a silent
        // fall-back to the generated texture would be reading from the wrong
        // place as well as from the wrong material.
        if (auto* pp = saver.apvts.getParameter ("position")) pp->setValueNotifyingHost (0.81f);

        juce::MemoryBlock blob;
        saver.getStateInformation (blob);
        std::printf ("6f. state size   %.0f kB for %.1f s of stereo source\n",
                     blob.getSize() / 1024.0,
                     saver.getSourceForDisplay().getNumSamples() / 48000.0);
        check (blob.getSize() > 200 * 1024, "the state is large enough to hold the audio");

        SporaliaProcessor loader;
        loader.prepareToPlay (sr, blockSize);
        loader.setStateInformation (blob.getData(), (int) blob.getSize());

        check (! loader.isUsingDefaultTexture(),  "a restored state is not on the generated texture");
        check (loader.getLoadedFileName() == sample.getFileName(),     "the file name survives");
        check (loader.getLoadedFilePath() == sample.getFullPathName(), "the full path survives");

        // The engine's own buffer, not the editor's display copy: the bug was
        // that the sound came back wrong, and only this buffer makes sound.
        const auto& before = saver.engine.getSource();
        const auto& after  = loader.engine.getSource();
        const bool sameShape = before.getNumSamples()  == after.getNumSamples()
                            && before.getNumChannels() == after.getNumChannels();
        check (sameShape, "the engine's sample has the same length and channel count");
        check (std::abs (loader.engine.getSourceRate() - saver.engine.getSourceRate()) < 1.0e-9,
               "the engine reads it back at the rate it was recorded at");

        float worst = 0.0f;
        if (sameShape)
            for (int ch = 0; ch < before.getNumChannels(); ++ch)
                for (int i = 0; i < before.getNumSamples(); ++i)
                    worst = juce::jmax (worst, std::abs (before.getSample (ch, i)
                                                       - after.getSample (ch, i)));
        std::printf ("   worst sample error %.2e\n", worst);
        check (sameShape && worst < 1.0e-6f, "the engine plays the file it came from");

        // And the display copy agrees with it, so the strip draws the truth.
        check (loader.getSourceForDisplay().getNumSamples() == after.getNumSamples(),
               "the waveform strip shows the same material");

        check (std::abs (loader.apvts.getRawParameterValue ("position")->load()
                        - saver.apvts.getRawParameterValue ("position")->load()) < 1.0e-5f,
               "the parameters come back with it");

        // And it has to sound, from the restored material rather than silence.
        auto b = render (loader, sr, blockSize, 3.0, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 55, 0.9f), 0);
        });
        auto st = analyse (b);
        std::printf ("   restored render  peak %.3f  rms %.4f\n", st.peak, st.rms);
        check (! st.bad && st.rms > 0.004f, "the restored sample sounds");
        writeWav (outDir.getChildFile ("state-restored.wav"), b, sr);

        // What the user sees after reopening the project: their file named
        // under the title, their waveform in the strip. Worth a picture,
        // because this is exactly what used to come back wrong.
        if (auto* ed = loader.createEditorIfNeeded())
        {
            ed->setSize (1400, 860);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);

            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true);
            auto png = outDir.getChildFile ("state-reloaded-gui.png");
            png.deleteFile();
            juce::FileOutputStream os (png);
            juce::PNGImageFormat fmt;
            // A picture for a person to judge; the label itself is checked
            // above, through getLoadedFileName/getLoadedFilePath.
            check (img.isValid() && fmt.writeImageToStream (img, os),
                   "the reopened editor renders for a look");

            loader.editorBeingDeleted (ed);
            delete ed;
        }
        else check (false, "editor created for the restored state");

        // Saving the restored instance again must neither stack a second copy
        // of the audio into the tree nor lose it.
        juce::MemoryBlock again;
        loader.getStateInformation (again);
        std::printf ("   re-saved size   %.0f kB\n", again.getSize() / 1024.0);
        check (again.getSize() < blob.getSize() * 11 / 10, "re-saving does not duplicate the sample");
        check (again.getSize() > blob.getSize() *  9 / 10, "re-saving keeps the sample");

        // The generated texture needs no payload at all, and a state saved on
        // it must pull an instance back off a user sample.
        SporaliaProcessor plain;
        plain.prepareToPlay (sr, blockSize);
        juce::MemoryBlock plainBlob;
        plain.getStateInformation (plainBlob);
        std::printf ("   texture state   %.1f kB\n", plainBlob.getSize() / 1024.0);
        check (plainBlob.getSize() < 8 * 1024, "saving the generated texture stays small");

        loader.setStateInformation (plainBlob.getData(), (int) plainBlob.getSize());
        check (loader.isUsingDefaultTexture(),      "a state with no sample returns to the texture");
        check (loader.getLoadedFilePath().isEmpty(), "and drops the stale path");
    }

    // --- 6g. a mono source, and a state whose audio is damaged ------------
    {
        // Mono at 44.1 kHz: a different channel count and a different rate
        // from everything else in this file, because that is where a
        // round trip through a codec usually goes wrong.
        const double msr = 44100.0;
        const int mlen = (int) (msr * 2.0);
        juce::AudioBuffer<float> mono (1, mlen);
        juce::Random mrng (99);
        for (int i = 0; i < mlen; ++i)
        {
            const double t = (double) i / msr;
            mono.setSample (0, i, (float) (0.4 * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t)
                                           + 0.05 * (mrng.nextDouble() - 0.5)));
        }
        auto monoFile = outDir.getChildFile ("source-mono.wav");
        monoFile.deleteFile();
        {
            juce::WavAudioFormat fmt;
            std::unique_ptr<juce::FileOutputStream> os (monoFile.createOutputStream());
            std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (os.get(), msr, 1, 24, {}, 0));
            if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (mono, 0, mlen); }
        }

        SporaliaProcessor ms;
        ms.prepareToPlay (sr, blockSize);
        check (ms.loadSampleFile (monoFile), "6g: a mono sample loads");

        juce::MemoryBlock mblob;
        ms.getStateInformation (mblob);

        SporaliaProcessor mload;
        mload.prepareToPlay (sr, blockSize);
        mload.setStateInformation (mblob.getData(), (int) mblob.getSize());

        const auto& mbefore = ms.engine.getSource();
        const auto& mafter  = mload.engine.getSource();
        check (mafter.getNumChannels() == 1 && mbefore.getNumSamples() == mafter.getNumSamples(),
               "a mono sample comes back mono and whole");
        check (std::abs (mload.engine.getSourceRate() - msr) < 1.0e-9,
               "a 44.1 kHz source keeps its rate");

        float mworst = 0.0f;
        if (mafter.getNumChannels() == 1 && mbefore.getNumSamples() == mafter.getNumSamples())
            for (int i = 0; i < mbefore.getNumSamples(); ++i)
                mworst = juce::jmax (mworst, std::abs (mbefore.getSample (0, i) - mafter.getSample (0, i)));
        std::printf ("6g. mono round trip  worst %.2e\n", mworst);
        check (mworst < 1.0e-6f, "the mono audio survives the round trip");

        // Now damage the stored audio, the way a truncated save or a bad
        // merge would, and check that the plugin says so instead of quietly
        // playing silence under the user's filename.
        SporaliaProcessor dsrc;
        dsrc.prepareToPlay (sr, blockSize);
        dsrc.loadSampleFile (sample);
        juce::MemoryBlock good;
        dsrc.getStateInformation (good);

        juce::MemoryBlock damaged;
        {
            std::unique_ptr<juce::XmlElement> xml (
                juce::AudioProcessor::getXmlFromBinary (good.getData(), (int) good.getSize()));
            check (xml != nullptr, "the saved state parses as XML");

            if (xml != nullptr)
                if (auto* child = xml->getChildByName ("SAMPLE"))
                {
                    auto flac = child->getStringAttribute ("flac");
                    check (flac.length() > 1000, "the state carries the audio as text");

                    // Rewrite a stretch in the middle: the header survives, so
                    // the decoder opens the stream and happily returns zeros.
                    auto broken = flac.substring (0, flac.length() / 2)
                                + juce::String::repeatedString ("A", 256)
                                + flac.substring (flac.length() / 2 + 256);
                    child->setAttribute ("flac", broken);
                    juce::AudioProcessor::copyXmlToBinary (*xml, damaged);
                }
        }

        if (damaged.getSize() > 0)
        {
            SporaliaProcessor dl;
            dl.prepareToPlay (sr, blockSize);
            dl.setStateInformation (damaged.getData(), (int) damaged.getSize());

            std::printf ("   damaged state label: \"%s\"\n",
                         dl.getLoadedFileName().toRawUTF8());
            check (dl.getLoadedFileName().contains ("not restored"),
                   "damaged audio is reported, not played as the user's sample");
            check (dl.getLoadedFilePath() == sample.getFullPathName(),
                   "the path survives even when the audio does not");
            check (dl.isUsingDefaultTexture(), "something still sounds");

            // Saving that project again must not finish the job: the name and
            // the path have to come back out.
            juce::MemoryBlock resaved;
            dl.getStateInformation (resaved);
            std::unique_ptr<juce::XmlElement> rx (
                juce::AudioProcessor::getXmlFromBinary (resaved.getData(), (int) resaved.getSize()));
            const bool keptLabel = rx != nullptr && rx->getChildByName ("SAMPLE") != nullptr
                                && rx->getChildByName ("SAMPLE")->getStringAttribute ("path")
                                     == sample.getFullPathName();
            check (keptLabel, "re-saving a damaged project keeps what is left of the sample");
        }
    }

    // --- 6h. the player's own sounds --------------------------------------
    {
        // Never the real one: a test has no business writing into the folder
        // a user keeps their sounds in.
        auto setPct = [] (SporaliaProcessor& pp, const char* id, float v)
        {
            if (auto* q = pp.apvts.getParameter (id))
                q->setValueNotifyingHost (q->convertTo0to1 (v));
        };

        const auto presetDir = outDir.getChildFile ("presets");
        presetDir.deleteRecursively();
        sporalia::setUserPresetFolder (presetDir);

        SporaliaProcessor keeper;
        keeper.prepareToPlay (sr, blockSize);
        check (keeper.loadSampleFile (sample), "6h: a sample to build a sound on");

        setPct (keeper, "position", 0.42f);
        setPct (keeper, "germinate", 0.6f);
        setPct (keeper, "size", 175.0f);

        check (keeper.saveUserPreset ("birch dust"), "a sound saves");
        check (sporalia::userPresetFile ("birch dust").existsAsFile(), "and lands in a file");
        check (sporalia::userPresetNames().contains ("birch dust"), "and shows up in the list");
        check (keeper.getCurrentPresetName() == "birch dust", "the header takes its name");
        check (! keeper.isCurrentSoundEdited(), "a freshly saved sound is not marked edited");

        // A fresh instance, on the generated texture, knows nothing.
        SporaliaProcessor player;
        player.prepareToPlay (sr, blockSize);
        check (player.isUsingDefaultTexture(), "the player starts on the texture");
        check (player.loadUserPreset ("birch dust"), "the sound loads back");

        check (player.getCurrentPresetName() == "birch dust", "under its own name");
        check (! player.isUsingDefaultTexture(), "and brings its sample with it");

        const auto& kept = keeper.engine.getSource();
        const auto& got  = player.engine.getSource();
        float pworst = 0.0f;
        const bool shape = kept.getNumSamples() == got.getNumSamples()
                        && kept.getNumChannels() == got.getNumChannels();
        if (shape)
            for (int ch = 0; ch < kept.getNumChannels(); ++ch)
                for (int i = 0; i < kept.getNumSamples(); ++i)
                    pworst = juce::jmax (pworst, std::abs (kept.getSample (ch, i) - got.getSample (ch, i)));
        std::printf ("6h. preset round trip  worst %.2e\n", pworst);
        check (shape && pworst < 1.0e-6f, "the preset's sample is the one that was saved");

        check (std::abs (player.apvts.getRawParameterValue ("position")->load() - 0.42f) < 1.0e-4f
            && std::abs (player.apvts.getRawParameterValue ("germinate")->load() - 0.6f) < 1.0e-4f,
               "the preset's parameters come with it");
        check (! player.isCurrentSoundEdited(), "a just-loaded sound is not marked edited");

        // Move one control and the header has to admit it.
        setPct (player, "scatter", 0.17f);
        check (player.isCurrentSoundEdited(), "moving a control marks the sound edited");

        auto b = render (player, sr, blockSize, 3.0, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 52, 0.9f), 0);
        });
        auto ps = analyse (b);
        std::printf ("   preset render  peak %.3f  rms %.4f\n", ps.peak, ps.rms);
        check (! ps.bad && ps.rms > 0.004f, "a loaded sound sounds");
        writeWav (outDir.getChildFile ("preset-birch-dust.wav"), b, sr);

        // A sound built on the generated texture carries no payload, and
        // taking it pulls an instance back off a user sample.
        SporaliaProcessor plainKeeper;
        plainKeeper.prepareToPlay (sr, blockSize);
        setPct (plainKeeper, "drift", 0.33f);
        check (plainKeeper.saveUserPreset ("plain texture"), "a texture sound saves");
        const auto plainSize = sporalia::userPresetFile ("plain texture").getSize();
        std::printf ("   texture preset %.1f kB, sample preset %.0f kB\n",
                     plainSize / 1024.0,
                     sporalia::userPresetFile ("birch dust").getSize() / 1024.0);
        check (plainSize < 8 * 1024, "a texture sound stays small");

        check (player.loadUserPreset ("plain texture"), "the texture sound loads");
        check (player.isUsingDefaultTexture(), "and takes the instance back to the texture");

        // A name that would wander out of the folder must not.
        const juce::String nasty = "../../escape: me?";
        check (sporalia::sanitisePresetName (nasty).isNotEmpty(), "a rough name is cleaned, not refused");
        check (player.saveUserPreset (nasty), "and saves");
        const auto escaped = sporalia::userPresetFile (nasty);
        check (escaped.existsAsFile() && escaped.getParentDirectory() == presetDir,
               "a rough name stays inside the preset folder");

        check (sporalia::sanitisePresetName ("CON") != "CON"
            && sporalia::sanitisePresetName ("con.wav") != "con.wav",
               "a name Windows reserves is nudged out of the way");

        // The session state remembers which sound is current.
        check (player.loadUserPreset ("birch dust"), "back to the saved sound");
        juce::MemoryBlock sblob;
        player.getStateInformation (sblob);
        SporaliaProcessor reopened;
        reopened.prepareToPlay (sr, blockSize);
        reopened.setStateInformation (sblob.getData(), (int) sblob.getSize());
        check (reopened.getCurrentPresetName() == "birch dust",
               "a reopened project still names the sound it was using");

        // Deleting leaves the sound playing but drops the name.
        check (player.deleteUserPreset ("plain texture"), "a sound deletes");
        check (! sporalia::userPresetNames().contains ("plain texture"), "and leaves the list");
        check (player.deleteUserPreset ("plain texture") == false, "deleting it twice fails quietly");

        check (player.loadUserPreset ("birch dust"), "reload for the picture");
        if (auto* ed = player.createEditorIfNeeded())
        {
            ed->setSize (1400, 860);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);

            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true);
            auto png = outDir.getChildFile ("user-preset-gui.png");
            png.deleteFile();
            juce::FileOutputStream os (png);
            juce::PNGImageFormat fmt;
            check (img.isValid() && fmt.writeImageToStream (img, os),
                   "the header renders with the user's own sound in it");

            // No picture of the opened browser: a PopupMenu becomes a real
            // window, and the bare X server the offline test runs under
            // answers that with BadAtom and kills the process. The menu is
            // judged by opening the plugin, like the rest of the surface.
            player.editorBeingDeleted (ed);
            delete ed;
        }
        else check (false, "editor created for a user preset");
    }

    // --- 6i. width ----------------------------------------------------------
    {
        std::printf ("\n--- width ---\n");

        auto renderAt = [&] (float pct, const char* file)
        {
            SporaliaProcessor pp;
            // Before prepareToPlay, so the width smoother starts at the value
            // under test instead of ramping to it across the first 20 ms.
            if (auto* q = pp.apvts.getParameter ("midigated"))
                q->setValueNotifyingHost (1.0f);
            if (auto* q = pp.apvts.getParameter ("width"))
                q->setValueNotifyingHost (q->convertTo0to1 (pct));
            pp.prepareToPlay (sr, blockSize);

            auto b = render (pp, sr, blockSize, 2.5, [] (juce::MidiBuffer& m, int pos)
            {
                if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
            });
            if (file != nullptr)
                writeWav (outDir.getChildFile (juce::String (file) + ".wav"), b, sr);
            return b;
        };

        // How much of the programme survives being summed to mono. For two
        // uncorrelated channels this is -3 dB; anything well below that would
        // mean parts of the signal are cancelling.
        auto monoDrop = [] (const juce::AudioBuffer<float>& b)
        {
            const auto* l = b.getReadPointer (0);
            const auto* r = b.getReadPointer (1);
            double st = 0.0, mo = 0.0;

            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                st += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
                const double m = 0.5 * ((double) l[i] + r[i]);
                mo += m * m;
            }

            if (st <= 0.0) return 0.0f;
            return (float) (10.0 * std::log10 (juce::jmax (1.0e-20, mo / st)));
        };

        const auto wide = renderAt (100.0f, "width-100");
        const auto mono = renderAt (0.0f,   "width-0");

        // At 0 the two channels must be the same signal, not merely similar.
        float worst = 0.0f;
        for (int i = 0; i < mono.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (mono.getSample (0, i)
                                                 - mono.getSample (1, i)));

        std::printf ("6i. width 0  L-R worst %.2e   mono sum %+.2f dB\n",
                     worst, monoDrop (mono));
        std::printf ("6i. width 100            mono sum %+.2f dB\n", monoDrop (wide));

        check (worst < 1.0e-6f, "width 0 gives identical channels");
        check (monoDrop (mono) > -0.1f, "width 0 loses nothing in mono");
        check (monoDrop (wide) < -2.0f, "width 100 is still wide");

        // 100 has to leave the sound alone, or the knob would quietly colour
        // every patch that never touches it. Two instances cannot be compared
        // sample for sample — each schedules its own grains — so the check is
        // that the stereo picture is the same width as an untouched instance.
        // The arithmetic itself is a bypass by construction: with w = 1,
        // mid + side and mid - side give back l and r exactly, and the code
        // skips the loop altogether at that setting.
        SporaliaProcessor ref;
        if (auto* q = ref.apvts.getParameter ("midigated"))
            q->setValueNotifyingHost (1.0f);
        ref.prepareToPlay (sr, blockSize);
        auto untouched = render (ref, sr, blockSize, 2.5, [] (juce::MidiBuffer& m, int pos)
        {
            if (pos == 0) m.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
        });

        const float dUntouched = monoDrop (untouched);
        const float dWide      = monoDrop (wide);

        std::printf ("6i. untouched %+.2f dB vs width 100 %+.2f dB\n",
                     dUntouched, dWide);
        // A whole decibel of slack: the two renders schedule different grains,
        // and that alone moves the figure by a few tenths. Tighter than this
        // and the test would fail on nothing but the dice.
        check (std::abs (dUntouched - dWide) < 1.0f, "width 100 leaves the width alone");
    }

    // --- 7. GUI snapshot ---------------------------------------------------
    {
        // A clean shot for the download page: a real preset, not whatever the
        // parameter-thrash test left behind.
        SporaliaProcessor shot;
        shot.prepareToPlay (sr, blockSize);

        const auto& bank = sporalia::factoryPresets();
        for (size_t i = 0; i < bank.size(); ++i)
            if (juce::String (bank[i].name) == "moss blanket")
                shot.setCurrentProgram ((int) i);

        // Let a chord ring so the display has grains in it.
        juce::AudioBuffer<float> warm (2, blockSize);
        for (int pos = 0; pos < (int) (sr * 1.5); pos += blockSize)
        {
            warm.clear();
            juce::MidiBuffer m;
            if (pos == 0)
                for (int n : { 36, 48, 55, 60 })
                    m.addEvent (juce::MidiMessage::noteOn (1, n, 0.85f), 0);
            shot.processBlock (warm, m);
        }

        if (auto* ed = shot.createEditorIfNeeded())
        {
            ed->setSize (1400, 860);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (2500);

            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true);
            auto png = outDir.getChildFile ("gui.png");
            png.deleteFile();
            juce::FileOutputStream os (png);
            juce::PNGImageFormat fmt;
            const bool ok = img.isValid() && fmt.writeImageToStream (img, os);
            std::printf ("7. gui snapshot  %d x %d\n", img.getWidth(), img.getHeight());
            check (ok && img.getWidth() == 1400, "editor renders a snapshot");

            shot.editorBeingDeleted (ed);
            delete ed;
        }
        else check (false, "editor created");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILURES",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
