#include "GranularEngine.h"
#include <limits>

GranularEngine::GranularEngine()
{
    rng.setSeedRandomly();
}

void GranularEngine::prepare (double newSampleRate, int maxBlockSize, int numChannels)
{
    sampleRate = newSampleRate;
    wetBuffer.setSize (juce::jmax (2, numChannels), maxBlockSize, false, false, true);

    // 2 seconds of regeneration line is plenty for the FEEDBACK control.
    feedbackBuffer.setSize (2, (int) (sampleRate * 2.0) + 4, false, false, true);

    for (auto& v : voices)
        v.adsr.setSampleRate (sampleRate);

    reset();
}

void GranularEngine::reset()
{
    for (auto& g : grains)
        g.active = false;

    for (auto& v : voices)
    {
        v.note = -1;
        v.envNow = 0.0f;
        v.samplesToNext = 0.0;
        v.adsr.reset();
    }

    playhead       = 0.0;
    samplesToNext  = 0.0;
    feedbackWrite  = 0;
    playheadPark   = false;
    driftValue     = 0.0;
    driftTarget    = 0.0;
    driftCountdown = 0;
    feedbackBuffer.clear();
    wetBuffer.clear();

    for (auto& f : filterL) f.reset();
    for (auto& f : filterR) f.reset();
    voiceCountDisplay.store (0);
}

void GranularEngine::setSource (juce::AudioBuffer<float>&& newSource, double newSourceRate)
{
    source     = std::move (newSource);
    sourceRate = newSourceRate;
    playhead   = 0.0;

    for (auto& g : grains)
        g.active = false;
}

//==============================================================================
// MIDI
//==============================================================================

void GranularEngine::updateAdsrParameters()
{
    juce::ADSR::Parameters p;
    p.attack  = juce::jmax (0.001f, params.attackMs * 0.001f);
    p.decay   = juce::jmax (0.001f, params.decayMs  * 0.001f);
    p.sustain = juce::jlimit (0.0f, 1.0f, params.sustain);
    p.release = juce::jmax (0.005f, params.releaseSec);

    if (juce::approximatelyEqual (p.attack,  lastAdsr.attack)
        && juce::approximatelyEqual (p.decay,   lastAdsr.decay)
        && juce::approximatelyEqual (p.sustain, lastAdsr.sustain)
        && juce::approximatelyEqual (p.release, lastAdsr.release))
        return;

    lastAdsr = p;
    for (auto& v : voices)
        v.adsr.setParameters (p);
}

int GranularEngine::allocateVoice()
{
    // Free slot first.
    for (size_t i = 0; i < voices.size(); ++i)
        if (voices[i].note < 0 && ! voices[i].adsr.isActive())
            return (int) i;

    // Otherwise steal the oldest voice that is already releasing, else the
    // oldest voice overall.
    int best = 0;
    juce::uint32 bestOrder = std::numeric_limits<juce::uint32>::max();
    bool foundReleasing = false;

    for (size_t i = 0; i < voices.size(); ++i)
    {
        const bool releasing = voices[i].note < 0;
        if (foundReleasing && ! releasing)
            continue;

        if ((releasing && ! foundReleasing) || voices[i].startOrder < bestOrder)
        {
            best = (int) i;
            bestOrder = voices[i].startOrder;
            foundReleasing = releasing;
        }
    }
    return best;
}

void GranularEngine::noteOn (int midiNote, float velocity)
{
    updateAdsrParameters();

    const int idx = allocateVoice();
    auto& v = voices[(size_t) idx];

    // Bump the generation so any grains still alive from the stolen voice
    // stop reading this slot's envelope.
    v.generation    = nextGeneration++;
    v.note          = midiNote;
    v.velocity      = juce::jlimit (0.05f, 1.0f, velocity);
    v.startOrder    = nextStartOrder++;
    v.samplesToNext = 0.0;   // first grain fires immediately
    v.adsr.setParameters (lastAdsr);
    v.adsr.noteOn();
}

void GranularEngine::noteOff (int midiNote)
{
    for (auto& v : voices)
    {
        if (v.note == midiNote)
        {
            v.note = -1;        // released, but the ADSR tail keeps sounding
            v.adsr.noteOff();
        }
    }
}

void GranularEngine::allNotesOff()
{
    for (auto& v : voices)
    {
        v.note = -1;
        v.adsr.noteOff();
    }
}

//==============================================================================
// Grains
//==============================================================================

float GranularEngine::readSourceInterpolated (int channel, double pos) const noexcept
{
    const int n = source.getNumSamples();
    if (n < 2)
        return 0.0f;

    // Wrap rather than clamp so long grains at the tail keep singing.
    while (pos < 0.0)          pos += (double) n;
    while (pos >= (double) n)  pos -= (double) n;

    const int   i0 = (int) pos;
    const int   i1 = (i0 + 1) % n;
    const float f  = (float) (pos - (double) i0);

    const auto* data = source.getReadPointer (juce::jmin (channel, source.getNumChannels() - 1));
    return data[i0] + f * (data[i1] - data[i0]);
}

/** SHAPE morphs the grain window from a sharp percussive decay (0) through a
    symmetric Hann (1). Implemented as a skewed raised cosine. */
float GranularEngine::windowValue (double phase) const noexcept
{
    phase = juce::jlimit (0.0, 1.0, phase);

    const double peak = juce::jmap ((double) params.shape, 0.02, 0.5);

    double warped;
    if (phase < peak)
        warped = 0.5 * (phase / peak);
    else
        warped = 0.5 + 0.5 * ((phase - peak) / juce::jmax (1.0e-6, 1.0 - peak));

    return (float) (0.5 - 0.5 * std::cos (warped * juce::MathConstants<double>::twoPi));
}

/** Nearest consonant interval to `semitones`, blended in by HARMONY.

    PITCH VAR on its own spreads grains across a continuum, which above a
    semitone or two stops being a chorus and becomes mud — the reason the
    old 23-semitone default sounded wrong. Snapping each grain to an
    octave, fifth, third or a partial of the harmonic series keeps a wide
    spread in tune, so the control becomes usable across its whole range. */
float GranularEngine::snapToHarmony (float semitones) const noexcept
{
    if (params.harmony <= 0.0f)
        return semitones;

    // Octaves, fifths and thirds either side, plus the 5th and 7th partials
    // above: consonant, and wide enough to spread a cloud across three
    // octaves without leaving the chord.
    static constexpr float intervals[] =
    {
        -24.0f, -19.02f, -12.0f, -7.0f, -5.0f, 0.0f,
          4.0f,   7.0f,  12.0f, 16.0f, 19.02f, 24.0f, 27.86f, 31.02f
    };

    float best = intervals[0];
    float bestDist = std::abs (semitones - best);

    for (const float iv : intervals)
    {
        const float d = std::abs (semitones - iv);
        if (d < bestDist) { bestDist = d; best = iv; }
    }

    return semitones + (best - semitones) * params.harmony;
}

void GranularEngine::spawnGrain (int voiceIndex, float semitoneOffset, float velocity)
{
    Grain* slot = nullptr;
    for (auto& g : grains)
        if (! g.active) { slot = &g; break; }

    if (slot == nullptr)
        return; // pool exhausted; density is already saturated

    const int n = source.getNumSamples();
    if (n < 4)
        return;

    // SCATTER sprays the read position around the playhead by up to a grain length.
    const double sizeSamples = (params.sizeMs * 0.001) * sampleRate;
    const double spray = (rng.nextDouble() * 2.0 - 1.0) * params.scatter * sizeSamples * 2.0;

    // DRIFT wanders the whole spawn point slowly, where SCATTER jumps per grain.
    const double wander = driftValue * params.drift * driftRegion * 0.5;

    double start = playhead + spray + wander;

    // Pitch-synchronous alignment. With a tonal source, grains that begin at
    // arbitrary points of the waveform sum at random phase: overlapping
    // grains reinforce or cancel, and a held note warbles. Snapping the read
    // position to whole periods of the source makes them phase-coherent, so
    // the note is steady. At 0 the grains are free, which is what a wash or
    // a noisy source wants.
    if (params.align > 0.0f && sourcePeriod > 1.0)
    {
        const double snapped = std::round (start / sourcePeriod) * sourcePeriod;
        start += (snapped - start) * (double) params.align;
    }

    while (start < 0.0)          start += (double) n;
    while (start >= (double) n)  start -= (double) n;

    // PITCH + the note's offset from the root + PITCH VAR, with the
    // source/host rate ratio folded in.
    const float spread = snapToHarmony ((rng.nextFloat() * 2.0f - 1.0f) * params.pitchVarSt);
    const float semis = params.pitchSt + semitoneOffset + spread;
    double inc = std::pow (2.0, semis / 12.0) * (sourceRate / sampleRate);
    if (params.reverse)
        inc = -inc;

    const float panPos = 0.5f + (rng.nextFloat() - 0.5f) * params.scatter;
    const float angle  = panPos * juce::MathConstants<float>::halfPi;

    slot->active   = true;
    slot->readPos  = start;
    slot->inc      = inc;
    slot->age      = 0.0;
    slot->lifetime = juce::jmax (16.0, sizeSamples);
    slot->gainL    = std::cos (angle) * velocity;
    slot->gainR    = std::sin (angle) * velocity;
    slot->voice    = voiceIndex;
    slot->voiceGen = voiceIndex >= 0 ? voices[(size_t) voiceIndex].generation : 0;

    slot->semis      = semis;
    slot->generation = 0;
    slot->hasSeeded  = false;

    // Exponential glide across the grain's own life, applied per sample so
    // no pow() is needed in the inner loop.
    slot->incMul = params.glideSt != 0.0f
                 ? std::pow (2.0, (double) params.glideSt / (12.0 * slot->lifetime))
                 : 1.0;
}

/** Sows a descendant from a grain that has reached its peak.

    The child picks up where the parent is in the source and steps to a
    consonant interval, so a cloud branches into something self-similar
    instead of thickening uniformly. Each generation is shorter and quieter
    than the last, which is what makes the branching die out on its own. */
void GranularEngine::seedFrom (const Grain& parent)
{
    Grain* slot = nullptr;
    for (auto& g : grains)
        if (! g.active) { slot = &g; break; }

    if (slot == nullptr)
        return;

    // Climbing intervals, so propagation opens upward like a fruiting body.
    static constexpr float steps[] = { 7.0f, 12.0f, 19.02f, 4.0f, 24.0f };
    const float step = steps[rng.nextInt (5)];

    const float semis = parent.semis + step;
    double inc = std::pow (2.0, semis / 12.0) * (sourceRate / sampleRate);
    if (params.reverse)
        inc = -inc;

    const float decay = std::pow (0.62f, (float) (parent.generation + 1));
    const float pan = 0.5f + (rng.nextFloat() - 0.5f) * params.scatter;
    const float angle = pan * juce::MathConstants<float>::halfPi;
    const float amp = juce::jmax (std::abs (parent.gainL), std::abs (parent.gainR)) * decay;

    slot->active     = true;
    slot->readPos    = parent.readPos;
    slot->inc        = inc;
    slot->age        = 0.0;
    slot->lifetime   = juce::jmax (16.0, parent.lifetime * 0.55);
    slot->gainL      = std::cos (angle) * amp;
    slot->gainR      = std::sin (angle) * amp;
    slot->voice      = parent.voice;
    slot->voiceGen   = parent.voiceGen;
    slot->semis      = semis;
    slot->generation = parent.generation + 1;
    slot->hasSeeded  = false;
    slot->incMul     = params.glideSt != 0.0f
                     ? std::pow (2.0, (double) params.glideSt / (12.0 * slot->lifetime))
                     : 1.0;
}

//==============================================================================

void GranularEngine::process (juce::AudioBuffer<float>& output)
{
    const int numSamples  = output.getNumSamples();
    const int numChannels = juce::jmin (2, output.getNumChannels());

    if (! hasSource())
    {
        // Nothing loaded: an instrument should be silent, not pass audio through.
        if (params.midiGated)
            output.clear();
        return;
    }

    updateAdsrParameters();
    wetBuffer.clear (0, numSamples);

    // DENSITY maps exponentially to grains/second: ~0.5 at 0%, ~120 at 100%.
    const double grainsPerSec = 0.5 * std::pow (240.0, (double) params.density);
    const double baseInterval = sampleRate / juce::jmax (0.5, grainsPerSec);

    const int    n           = source.getNumSamples();
    const double regionStart = params.position * (double) n;
    const double regionLen   = juce::jlimit (64.0, (double) n,
                                             params.lengthSec * sourceRate);

    driftRegion = regionLen;

    const int    driftPeriod = juce::jmax (1, (int) (sampleRate * 0.25));
    const double driftSlew   = 1.0 / (double) driftPeriod;

    if (playheadPark)
    {
        playhead = regionStart;
        playheadPark = false;
    }

    const double playheadInc = params.freeze ? 0.0
                                             : (double) params.stretch * (sourceRate / sampleRate);

    const int   fbLen  = feedbackBuffer.getNumSamples();
    const int   fbTime = juce::jmax (1, (int) (sampleRate * 0.037));
    const float fbAmt  = params.feedback * 0.92f;

    // Filter coefficients once per block per voice: the envelope moves far
    // more slowly than a block, and tan() per sample would not earn its cost.
    {
        const double q = 0.7 + (double) params.resonance * 11.3;

        auto cutoffFor = [this, &q] (int note, float env)
        {
            double hz = (double) params.cutoffHz;

            if (params.keyTrack > 0.0f && note >= 0)
                hz *= std::pow (2.0, (double) params.keyTrack * (note - params.rootNote) / 12.0);

            if (params.filterEnv != 0.0f)
                hz *= std::pow (2.0, (double) params.filterEnv * (double) env * 4.0);

            return hz;
        };

        for (int v = 0; v < maxVoices; ++v)
        {
            const auto& vo = voices[(size_t) v];
            const double hz = cutoffFor (vo.note, vo.envNow);
            filterL[(size_t) v].set (hz, q, sampleRate);
            filterR[(size_t) v].set (hz, q, sampleRate);
        }

        const double droneHz = cutoffFor (-1, 1.0f);
        filterL[(size_t) maxVoices].set (droneHz, q, sampleRate);
        filterR[(size_t) maxVoices].set (droneHz, q, sampleRate);
    }

    // Expected window sum at this density and grain size: mean window value
    // of about 0.5, times the mean equal-power pan gain of about 0.707.
    const float expectedOverlap = (float) juce::jmax (0.25, grainsPerSec * (params.sizeMs * 0.001));
    const float winFloor = juce::jmax (0.05f, expectedOverlap * 0.354f * 0.75f);

    int liveVoices = 0;

    for (int i = 0; i < numSamples; ++i)
    {
        // ---- drift random walk ------------------------------------------
        if (--driftCountdown <= 0)
        {
            driftCountdown = driftPeriod;
            driftTarget    = rng.nextDouble() * 2.0 - 1.0;
        }
        driftValue += (driftTarget - driftValue) * driftSlew * 2.0;

        // ---- voice envelopes + per-voice grain scheduling ----------------
        if (params.midiGated)
        {
            liveVoices = 0;

            for (size_t vi = 0; vi < voices.size(); ++vi)
            {
                auto& v = voices[vi];

                if (! v.adsr.isActive())
                {
                    v.envNow = 0.0f;
                    continue;
                }

                v.envNow = v.adsr.getNextSample();

                // A held voice whose envelope has decayed to nothing — a
                // percussive patch with no sustain — is silent but still
                // allocated. It must not count toward the voice scaling
                // below, or every later note is attenuated by a note that
                // can no longer be heard, and it is not worth spawning
                // grains that will be multiplied by zero.
                if (v.envNow < 1.0e-4f)
                    continue;

                ++liveVoices;

                if (v.samplesToNext <= 0.0)
                {
                    const float offset = (float) (v.note >= 0 ? v.note - params.rootNote : 0);
                    spawnGrain ((int) vi, offset, v.velocity);
                    const double j = 1.0 + (rng.nextDouble() * 2.0 - 1.0) * params.jitter;
                    v.samplesToNext = baseInterval * juce::jmax (0.05, j);
                }
                v.samplesToNext -= 1.0;
            }
        }
        else
        {
            // Ungated: the original free-running drone.
            if (samplesToNext <= 0.0)
            {
                spawnGrain (-1, 0.0f, 1.0f);
                const double j = 1.0 + (rng.nextDouble() * 2.0 - 1.0) * params.jitter;
                samplesToNext = baseInterval * juce::jmax (0.05, j);
            }
            samplesToNext -= 1.0;
        }

        // ---- grain summing, per voice -----------------------------------
        //
        // Grains are accumulated into their own voice before filtering, so
        // every note gets its own filter sweep. Summing first and filtering
        // once would make the whole instrument share one envelope, which is
        // what makes a granular patch sound like one texture rather than
        // several notes.
        for (int v = 0; v <= maxVoices; ++v)
        {
            voiceAccL[v] = voiceAccR[v] = 0.0f;
            voiceWinL[v] = voiceWinR[v] = 0.0f;
        }

        for (auto& g : grains)
        {
            if (! g.active)
                continue;

            float env = 1.0f;

            if (g.voice >= 0)
            {
                auto& v = voices[(size_t) g.voice];

                // The slot was stolen out from under this grain: let it go.
                if (v.generation != g.voiceGen)
                {
                    g.active = false;
                    continue;
                }
                env = v.envNow;
            }

            const double phase = g.age / g.lifetime;
            const float  w     = windowValue (phase) * env;

            const float s0 = readSourceInterpolated (0, g.readPos);
            const float s1 = source.getNumChannels() > 1
                           ? readSourceInterpolated (1, g.readPos)
                           : s0;

            const int slot = g.voice >= 0 ? g.voice : maxVoices;
            voiceAccL[slot] += s0 * w * g.gainL;
            voiceAccR[slot] += s1 * w * g.gainR;
            // Only grains sown by the scheduler count toward the overlap-add
            // denominator. Propagated descendants sit at other pitches: they
            // are a layer on top, not another copy of the same material, and
            // counting them would make GERMINATE quieten the sound it is
            // supposed to enrich.
            if (g.generation == 0)
            {
                voiceWinL[slot] += w * g.gainL;
                voiceWinR[slot] += w * g.gainR;
            }

            g.readPos += g.inc;
            g.inc     *= g.incMul;
            g.age     += 1.0;

            // Seed a descendant once, at the grain's peak, where the parent
            // is loudest and the handover is least audible as a seam.
            if (params.germinate > 0.0f
                && ! g.hasSeeded
                && g.generation < maxGeneration
                && phase > 0.45)
            {
                g.hasSeeded = true;

                // Thinned per generation, or the first cloud never stops
                // reproducing.
                const float p = params.germinate * std::pow (0.55f, (float) g.generation);
                if (rng.nextFloat() < p)
                    seedFrom (g);
            }

            if (g.age >= g.lifetime)
                g.active = false;
        }

        // Constant-overlap-add. How many grains happen to overlap at any
        // instant varies, and with it the level: a held note pulses at a few
        // Hz even though the source is steady. Dividing by the window sum
        // rather than by the expected overlap makes the output follow the
        // source, not the accident of how many grains are sounding.
        //
        // The floor stops a sparse patch from being boosted up to continuous
        // level: below it the output stays proportional to the grains that
        // are actually there, which is what keeps a percussive patch sparse.
        float l = 0.0f, r = 0.0f;
        for (int v = 0; v <= maxVoices; ++v)
        {
            if (voiceAccL[v] == 0.0f && voiceAccR[v] == 0.0f)
                continue;

            l += filterL[(size_t) v].lowpass (voiceAccL[v] / juce::jmax (winFloor, voiceWinL[v]));
            r += filterR[(size_t) v].lowpass (voiceAccR[v] / juce::jmax (winFloor, voiceWinR[v]));
        }

        // ---- feedback line ------------------------------------------------
        const int readIdx = (feedbackWrite - fbTime + fbLen) % fbLen;
        const float fl = feedbackBuffer.getSample (0, readIdx);
        const float fr = feedbackBuffer.getSample (1, readIdx);

        l += fl * fbAmt;
        r += fr * fbAmt;

        feedbackBuffer.setSample (0, feedbackWrite, juce::jlimit (-4.0f, 4.0f, l));
        feedbackBuffer.setSample (1, feedbackWrite, juce::jlimit (-4.0f, 4.0f, r));
        feedbackWrite = (feedbackWrite + 1) % fbLen;

        wetBuffer.setSample (0, i, l);
        if (wetBuffer.getNumChannels() > 1)
            wetBuffer.setSample (1, i, r);

        // ---- playhead ------------------------------------------------------
        playhead += playheadInc;
        if (playhead >= regionStart + regionLen)
            playhead = regionStart;
        if (playhead < regionStart)
            playhead = regionStart + regionLen;
        if (playhead >= (double) n)
            playhead -= (double) n;
    }

    playheadDisplay.store ((float) (playhead / juce::jmax (1, n)));
    voiceCountDisplay.store (params.midiGated ? liveVoices : -1);

    // Grain sums get loud fast; normalise roughly by expected overlap.
    //
    // Voices need a gentler law than grains do. Uncorrelated voices sum to
    // about sqrt(N) in amplitude, so dividing by sqrt(N) would cancel that
    // exactly and a six-note chord would land at the same level as one note.
    // Folding in sqrt(N) instead leaves N^0.25 of growth: a chord is audibly
    // bigger than a single note without being six times louder.
    const double voiceScale = params.midiGated
                            ? std::sqrt ((double) juce::jmax (1, liveVoices))
                            : 1.0;
    // Overlap is already handled by the normalisation above, so only the
    // voice count is left to compensate for here.
    const float wetGain = params.mix * params.outputGain * 0.42f
                        / std::sqrt ((float) voiceScale);

    // As an instrument there is no dry signal to keep: MIX scales the grains
    // against silence rather than against the input.
    const float dryGain = params.midiGated ? 0.0f : (1.0f - params.mix);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        output.applyGain (ch, 0, numSamples, dryGain);
        output.addFrom (ch, 0, wetBuffer, juce::jmin (ch, wetBuffer.getNumChannels() - 1),
                        0, numSamples, wetGain);
    }
}
