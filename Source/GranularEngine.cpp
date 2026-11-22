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
    while (start < 0.0)          start += (double) n;
    while (start >= (double) n)  start -= (double) n;

    // PITCH + the note's offset from the root + PITCH VAR, with the
    // source/host rate ratio folded in.
    const float semis = params.pitchSt + semitoneOffset
                      + (rng.nextFloat() * 2.0f - 1.0f) * params.pitchVarSt;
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

        // ---- grain summing ----------------------------------------------
        float l = 0.0f, r = 0.0f;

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

            l += s0 * w * g.gainL;
            r += s1 * w * g.gainR;

            g.readPos += g.inc;
            g.age     += 1.0;

            if (g.age >= g.lifetime)
                g.active = false;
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
    const float overlap = (float) juce::jmax (1.0, grainsPerSec * (params.sizeMs * 0.001) * voiceScale);

    const float wetGain = params.mix * params.outputGain / std::sqrt (overlap);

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
