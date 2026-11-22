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
    float pitchSt    = -7.0f;   // base transposition in semitones
    float density    = 0.67f;   // 0..1 -> grains per second (exponential)
    float sizeMs     = 410.0f;  // grain duration
    float pitchVarSt = 23.0f;   // +/- random transposition per grain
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

    // --- MIDI / voicing ---------------------------------------------------
    bool  midiGated  = true;    // true: sounds only while notes are held
    int   rootNote   = 60;      // the note that plays at PITCH with no offset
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

    void setParams (const GrainParams& p) noexcept { params = p; }

    // --- MIDI -------------------------------------------------------------
    void noteOn (int midiNote, float velocity);
    void noteOff (int midiNote);
    void allNotesOff();

    /** Parks the playhead so the next block starts at the region start.
        Frozen presets would otherwise read from wherever the playhead
        happened to stop, and would not sound the same twice. */
    void resetPlayhead() noexcept { playheadPark = true; }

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
    };

    void  spawnGrain (int voiceIndex, float semitoneOffset, float velocity);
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

    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> feedbackBuffer;
    int feedbackWrite = 0;

    std::atomic<float> playheadDisplay   { 0.0f };
    std::atomic<int>   voiceCountDisplay { 0 };
};
