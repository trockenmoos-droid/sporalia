#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <vector>

/** Parameters the engine reads once per block. */
struct GrainParams
{
    float position   = 0.327f;  // 0..1 start of the read region in the source
    float lengthSec  = 7.34f;   // size of the read region
    float pitchSt    = 0.0f;   // base transposition in semitones
    float density    = 0.67f;   // 0..1 -> grains per second (exponential)
    float sizeMs     = 410.0f;  // grain duration
    float pitchVarSt = 1.5f;   // +/- random transposition per grain
    float scatter    = 0.68f;   // stereo spread + read-position spray
    float shape      = 0.73f;   // 0 = percussive decay, 1 = symmetric hann
    float feedback   = 0.41f;   // regeneration into the grain buffer
    float stretch    = 1.42f;   // playhead advance rate through the source
    float mix        = 0.63f;   // dry/wet
    float jitter     = 0.31f;   // timing irregularity of the scheduler
    float drift      = 0.0f;    // random-walk wander of the read position
    bool  reverse    = false;   // DIRECTION forward/reverse
    bool  freeze     = false;   // SLEEP: playhead stops advancing
    float outputGain = 1.0f;

    // --- what turns a grain cloud into an instrument ----------------------
    float align      = 0.0f;    // 0 = free grain phase, 1 = snapped to the
                                // source period (pitch-synchronous)
    float cutoffHz   = 18000.0f;
    float resonance  = 0.0f;    // 0..1 -> Q 0.7 .. 12
    float filterEnv  = 0.0f;    // -1..1, octaves of sweep from the envelope
    float keyTrack   = 0.0f;    // 0..1, cutoff follows the played note

    // --- the three that are Sporalia's own --------------------------------

    /** GERMINATE: probability that a grain, at its peak, seeds a descendant
        grain which carries on from where it left off, a consonant interval
        away and shorter-lived. Clouds then branch and thin out on their own
        rather than being a flat stream at one density. */
    float germinate  = 0.0f;    // 0..1

    /** HARMONY: how strongly each grain's random transposition snaps to a
        consonant interval. At 0, PITCH VAR is the usual microtonal smear;
        at 1 every grain lands on an octave, fifth or third of the played
        note, so a wide spread is a chord rather than a blur. */
    float harmony    = 0.0f;    // 0..1

    /** GLIDE: semitones a grain travels across its own lifetime. Each grain
        becomes a gesture instead of a static fragment. */
    float glideSt    = 0.0f;    // -24..+24

    // --- MIDI / voicing ---------------------------------------------------
    bool  midiGated  = true;    // true: sounds only while notes are held
    int   rootNote   = 48;      // the note that plays at PITCH with no offset
    float attackMs   = 8.0f;
    float decayMs    = 326.0f;
    float sustain    = 1.0f;    // 0..1 linear
    float releaseSec = 1.82f;
};

class GranularEngine
{
public:
    GranularEngine();

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    void setSource (juce::AudioBuffer<float>&& newSource, double sourceSampleRate);
    bool hasSource() const noexcept { return source.getNumSamples() > 0; }

    /** The material the engine actually reads. The editor draws from its own
        copy in the processor; this is the one that makes the sound, which is
        what a state round trip has to get right. */
    const juce::AudioBuffer<float>& getSource() const noexcept { return source; }
    double getSourceRate() const noexcept { return sourceRate; }

    void setParams (const GrainParams& p) noexcept { params = p; }

    // --- MIDI -------------------------------------------------------------
    void noteOn (int midiNote, float velocity);
    void noteOff (int midiNote);
    void allNotesOff();

    /** Parks the playhead so the next block starts at the region start.
        Frozen presets would otherwise read from wherever the playhead
        happened to stop, and would not sound the same twice. */
    void resetPlayhead() noexcept { playheadPark = true; }

    /** Period of the source's fundamental, in source samples. Grain
        alignment snaps to this, so overlapping grains stay phase-coherent
        instead of beating against each other. */
    void setSourcePeriod (double samples) noexcept { sourcePeriod = samples; }

    void process (juce::AudioBuffer<float>& output);

    float getPlayheadNormalised() const noexcept { return playheadDisplay.load(); }
    int   getActiveVoiceCount()   const noexcept { return voiceCountDisplay.load(); }

    static constexpr int maxGrains = 512;
    static constexpr int maxVoices = 16;

private:
    /** One held note. Grains belong to a voice and are scaled by its envelope,
        which is what makes this an instrument rather than a drone. */
    struct Voice
    {
        int          note       = -1;
        float        velocity   = 0.0f;
        unsigned int generation = 0;   // guards orphaned grains after stealing
        juce::ADSR   adsr;
        float        envNow     = 0.0f;
        double       samplesToNext = 0.0;   // per-voice grain scheduler
        juce::uint32 startOrder = 0;        // for oldest-first stealing
    };

    /** Topology-preserving state-variable filter (Cytomic). One per voice,
        so each note gets its own sweep rather than everything sharing one. */
    struct SVF
    {
        float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        float ic1 = 0.0f, ic2 = 0.0f;

        void set (double cutoff, double q, double sr) noexcept
        {
            cutoff = juce::jlimit (20.0, sr * 0.45, cutoff);
            g  = (float) std::tan (juce::MathConstants<double>::pi * cutoff / sr);
            k  = (float) (1.0 / juce::jmax (0.5, q));
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        inline float lowpass (float v0) noexcept
        {
            const float v3 = v0 - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            return v2;
        }

        void reset() noexcept { ic1 = ic2 = 0.0f; }
    };

    struct Grain
    {
        bool         active   = false;
        double       readPos  = 0.0;
        double       inc      = 1.0;
        double       age      = 0.0;
        double       lifetime = 0.0;
        float        gainL    = 0.0f;
        float        gainR    = 0.0f;
        int          voice    = -1;    // -1 = ungated drone
        unsigned int voiceGen = 0;

        double       incMul   = 1.0;   // per-sample glide factor
        int          generation = 0;   // 0 = sown by the scheduler
        bool         hasSeeded  = false;
        float        semis    = 0.0f;  // this grain's own transposition
    };

    /** How far propagation may go. Without a ceiling a cloud feeds itself. */
    static constexpr int maxGeneration = 3;

    void  spawnGrain (int voiceIndex, float semitoneOffset, float velocity);
    void  seedFrom (const Grain& parent);
    float snapToHarmony (float semitones) const noexcept;
    float windowValue (double phase) const noexcept;
    float readSourceInterpolated (int channel, double pos) const noexcept;
    void  updateAdsrParameters();
    int   allocateVoice();

    juce::AudioBuffer<float> source;
    double sourceRate = 44100.0;
    double sampleRate = 44100.0;

    std::vector<Grain> grains { (size_t) maxGrains };
    std::array<Voice, (size_t) maxVoices> voices;
    unsigned int nextGeneration = 1;
    juce::uint32 nextStartOrder = 1;

    GrainParams params;
    juce::ADSR::Parameters lastAdsr;

    double playhead      = 0.0;
    double samplesToNext = 0.0;   // drone scheduler (ungated mode)
    juce::Random rng;

    double driftValue     = 0.0;
    double driftTarget    = 0.0;
    int    driftCountdown = 0;
    double driftRegion    = 0.0;
    bool   playheadPark   = false;
    double sourcePeriod   = 0.0;

    // One filter pair per voice, plus one for the ungated drone path.
    std::array<SVF, (size_t) maxVoices + 1> filterL, filterR;
    float voiceAccL[(size_t) maxVoices + 1] {};
    float voiceAccR[(size_t) maxVoices + 1] {};
    // Running sum of the window values contributing to each voice, for
    // constant-overlap-add normalisation.
    float voiceWinL[(size_t) maxVoices + 1] {};
    float voiceWinR[(size_t) maxVoices + 1] {};

    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> feedbackBuffer;
    int feedbackWrite = 0;

    std::atomic<float> playheadDisplay   { 0.0f };
    std::atomic<int>   voiceCountDisplay { 0 };
};
