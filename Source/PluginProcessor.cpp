#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DefaultTexture.h"
#include "Presets.h"
#include "UserPresets.h"


using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
    // The branch of the session state that carries the user's sample.
    const juce::Identifier sampleTag { "SAMPLE" };

    // A granular source longer than this is a sample library, not a texture,
    // and nobody wants it inside their project file. Counted in seconds: as a
    // sample count it meant four minutes at 44.1 kHz, which is how a project
    // file quietly grows to fifty megabytes.
    constexpr double maxSourceSeconds = 60.0;

    juce::int64 sourceSampleLimit (double rate) noexcept
    {
        // The second ceiling catches a corrupt header claiming an absurd rate.
        return juce::jlimit ((juce::int64) 1, (juce::int64) (maxSourceSeconds * 192000.0),
                             (juce::int64) (maxSourceSeconds * juce::jmax (1.0, rate)));
    }

    /** FNV-1a over the compressed bytes. juce::MD5 lives in a module this
        plugin does not link, and nothing here needs a cryptographic hash:
        the question is only whether the bytes are the ones we wrote. */
    juce::String checksumOf (const juce::MemoryBlock& block)
    {
        juce::uint64 h = 0xcbf29ce484222325ULL;

        const auto* b = static_cast<const juce::uint8*> (block.getData());
        for (size_t i = 0; i < block.getSize(); ++i)
            h = (h ^ b[i]) * 0x100000001b3ULL;

        return juce::String::toHexString ((juce::int64) h);
    }

    /** FLAC-compresses a buffer into memory. 24 bit: enough headroom that
        grains sound identical to the file they came from, and roughly half
        the size of the raw floats. */
    bool encodeSampleToFlac (const juce::AudioBuffer<float>& buf, double rate,
                             juce::MemoryBlock& dest)
    {
        dest.reset();

        if (buf.getNumSamples() <= 0 || rate <= 0.0
            || ! juce::isPositiveAndBelow (buf.getNumChannels() - 1, 8))
            return false;

        juce::FlacAudioFormat flac;
        auto stream = std::make_unique<juce::MemoryOutputStream> (dest, false);

        std::unique_ptr<juce::AudioFormatWriter> writer (
            flac.createWriterFor (stream.get(), rate,
                                  (unsigned int) buf.getNumChannels(), 24, {}, 5));

        if (writer == nullptr)
            return false;

        stream.release();   // the writer owns the stream from here

        const bool ok = writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
        writer.reset();     // closes the FLAC stream and flushes it into dest

        return ok && dest.getSize() > 0;
    }

    /** Reads back what encodeSampleToFlac wrote. */
    bool decodeFlacToBuffer (const juce::MemoryBlock& src,
                             juce::AudioBuffer<float>& dest, double& rate)
    {
        if (src.getSize() == 0)
            return false;

        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> reader (
            flac.createReaderFor (new juce::MemoryInputStream (src, false), true));

        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0)
            return false;

        const int numSamples = (int) juce::jmin (reader->lengthInSamples,
                                                 sourceSampleLimit (reader->sampleRate));

        dest.setSize ((int) reader->numChannels, numSamples, false, true, false);
        reader->read (&dest, 0, numSamples, 0, true, true);
        rate = reader->sampleRate;

        return rate > 0.0;
    }
}

namespace pid
{
    const juce::String position   { "position" };
    const juce::String length     { "length" };
    const juce::String pitch      { "pitch" };
    const juce::String density    { "density" };
    const juce::String size       { "size" };
    const juce::String pitchVar   { "pitchvar" };
    const juce::String scatter    { "scatter" };
    const juce::String shape      { "shape" };
    const juce::String feedback   { "feedback" };
    const juce::String stretch    { "stretch" };
    const juce::String mix        { "mix" };
    const juce::String jitter     { "jitter" };
    const juce::String drift      { "drift" };
    const juce::String align      { "align" };
    const juce::String cutoff     { "cutoff" };
    const juce::String resonance  { "resonance" };
    const juce::String filterEnv  { "filterenv" };
    const juce::String keyTrack   { "keytrack" };
    const juce::String reverbSize { "reverbsize" };
    const juce::String reverbMix  { "reverbmix" };
    const juce::String germinate  { "germinate" };
    const juce::String harmony    { "harmony" };
    const juce::String glide      { "glide" };
    const juce::String reverse    { "reverse" };
    const juce::String freeze     { "freeze" };
    const juce::String width      { "width" };
    const juce::String output     { "output" };
    const juce::String midiGated  { "midigated" };
    const juce::String rootNote   { "rootnote" };
    const juce::String attack     { "attack" };
    const juce::String decay      { "decay" };
    const juce::String sustain    { "sustain" };
    const juce::String release    { "release" };
}

APVTS::ParameterLayout SporaliaProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;
    using R = juce::NormalisableRange<float>;
    using A = juce::AudioParameterFloatAttributes;

    // Readable value text, in the editor and in the host's automation lane.
    auto pct = [] { return A().withStringFromValueFunction ([] (float v, int)
                    { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }); };
    auto unit = [] (const char* u, int dp) { return A().withStringFromValueFunction (
                    [u, dp] (float v, int) { return juce::String (v, dp) + " " + u; }); };
    auto semis = [] { return A().withStringFromValueFunction ([] (float v, int)
                    { return (v > 0.0f ? "+" : "") + juce::String (v, 2) + " st"; }); };
    auto times = [] { return A().withStringFromValueFunction ([] (float v, int)
                    { return juce::String (v, 2) + " x"; }); };
    auto noteName = [] { return juce::AudioParameterIntAttributes().withStringFromValueFunction (
                    [] (int v, int) { return juce::MidiMessage::getMidiNoteName (v, true, true, 3); }); };

    APVTS::ParameterLayout layout;

    layout.add (std::make_unique<P> (juce::ParameterID { pid::position, 1 }, "Position",
                                     R { 0.0f, 1.0f }, 0.327f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::length, 1 }, "Length",
                                     R { 0.05f, 30.0f, 0.0f, 0.4f }, 7.34f, unit ("s", 2)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::pitch, 1 }, "Pitch",
                                     R { -24.0f, 24.0f, 0.01f }, 0.0f, semis()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::density, 1 }, "Density",
                                     R { 0.0f, 1.0f }, 0.67f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::size, 1 }, "Size",
                                     R { 5.0f, 2000.0f, 0.0f, 0.35f }, 410.0f, unit ("ms", 0)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::pitchVar, 1 }, "Pitch Var",
                                     R { 0.0f, 36.0f, 0.01f }, 1.5f, unit ("st", 1)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::scatter, 1 }, "Scatter",
                                     R { 0.0f, 1.0f }, 0.68f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::shape, 1 }, "Shape",
                                     R { 0.0f, 1.0f }, 0.73f, unit ("", 2)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::feedback, 1 }, "Feedback",
                                     R { 0.0f, 1.0f }, 0.41f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::stretch, 1 }, "Stretch",
                                     R { 0.0f, 4.0f, 0.001f }, 1.42f, times()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::mix, 1 }, "Mix",
                                     R { 0.0f, 1.0f }, 0.63f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::jitter, 1 }, "Jitter",
                                     R { 0.0f, 1.0f }, 0.31f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::drift, 1 }, "Drift",
                                     R { 0.0f, 1.0f }, 0.0f, pct()));
    // ALIGN: pitch-synchronous grain placement. The single control that
    // decides between a steady played note and a wash.
    layout.add (std::make_unique<P> (juce::ParameterID { pid::align, 1 }, "Align",
                                     R { 0.0f, 1.0f }, 0.85f, pct()));

    layout.add (std::make_unique<P> (juce::ParameterID { pid::cutoff, 1 }, "Cutoff",
                                     R { 20.0f, 20000.0f, 0.0f, 0.25f }, 18000.0f,
                                     A().withStringFromValueFunction ([] (float v, int)
                                     { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz"
                                                           : juce::String (v, 0) + " Hz"; })));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::resonance, 1 }, "Resonance",
                                     R { 0.0f, 1.0f }, 0.08f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::filterEnv, 1 }, "Filter Env",
                                     R { -1.0f, 1.0f, 0.001f }, 0.0f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::keyTrack, 1 }, "Key Track",
                                     R { 0.0f, 1.0f }, 0.0f, pct()));

    layout.add (std::make_unique<P> (juce::ParameterID { pid::reverbSize, 1 }, "Space Size",
                                     R { 0.0f, 1.0f }, 0.55f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::reverbMix, 1 }, "Space",
                                     R { 0.0f, 1.0f }, 0.18f, pct()));

    layout.add (std::make_unique<P> (juce::ParameterID { pid::germinate, 1 }, "Germinate",
                                     R { 0.0f, 1.0f }, 0.0f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::harmony, 1 }, "Harmony",
                                     R { 0.0f, 1.0f }, 0.0f, pct()));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::glide, 1 }, "Glide",
                                     R { -24.0f, 24.0f, 0.01f }, 0.0f, semis()));

    // The grains are spread across the stereo field and the source material
    // carries each harmonic at a different phase per channel, which is what
    // makes the instrument wide. Summed to mono that costs the 3 dB any pair
    // of uncorrelated channels costs — nothing cancels, but the level drops.
    // This is the way out for anyone mixing for a phone: at 0 the two
    // channels are identical, at 100 nothing is touched.
    layout.add (std::make_unique<P> (juce::ParameterID { pid::width, 1 }, "Width",
                                     R { 0.0f, 100.0f, 0.1f }, 100.0f, unit ("%", 0)));

    layout.add (std::make_unique<P> (juce::ParameterID { pid::output, 1 }, "Output",
                                     R { -24.0f, 12.0f, 0.1f }, -4.2f, unit ("dB", 1)));

    // Grain envelope, from the ADSR row in the mockup. Applied per voice.
    layout.add (std::make_unique<P> (juce::ParameterID { pid::attack, 1 }, "Attack",
                                     R { 0.5f, 5000.0f, 0.0f, 0.3f }, 8.0f, unit ("ms", 0)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::decay, 1 }, "Decay",
                                     R { 1.0f, 8000.0f, 0.0f, 0.3f }, 326.0f, unit ("ms", 0)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::sustain, 1 }, "Sustain",
                                     R { -60.0f, 0.0f, 0.1f }, 0.0f, unit ("dB", 1)));
    layout.add (std::make_unique<P> (juce::ParameterID { pid::release, 1 }, "Release",
                                     R { 0.005f, 15.0f, 0.0f, 0.4f }, 1.82f, unit ("s", 2)));

    layout.add (std::make_unique<juce::AudioParameterInt> (
                    juce::ParameterID { pid::rootNote, 1 }, "Root Note", 0, 127, sporalia::defaultTextureRoot, noteName()));

    // Off turns the instrument back into the free-running drone, which is
    // useful on a sustained pad track with no MIDI.
    layout.add (std::make_unique<B> (juce::ParameterID { pid::midiGated, 1 },
                                     "MIDI Gate", true));

    layout.add (std::make_unique<B> (juce::ParameterID { pid::reverse, 1 }, "Reverse", false));
    layout.add (std::make_unique<B> (juce::ParameterID { pid::freeze, 1 },  "Sleep",   false));

    return layout;
}

SporaliaProcessor::SporaliaProcessor()
    // A pure instrument: output bus only. Hosts then show it in the
    // instrument list rather than as an effect, and VST3 validators don't
    // complain about an unused input bus.
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SPORALIA", createLayout())
{
    formatManager.registerBasicFormats();

    // Load the generated texture straight away: an instrument that is silent
    // until you find a WAV makes a poor first impression.
    loadDefaultTexture();
}

void SporaliaProcessor::loadDefaultTexture()
{
    auto texture = sporalia::generateDefaultTexture();

    {
        const juce::ScopedLock sl (sampleLock);
        const juce::ScopedLock dl (displayLock);

        displayBuffer.makeCopyOf (texture);
        loadedFileName   = sporalia::defaultTextureName();
        sampleName       = {};
        loadedFilePath   = {};
        loadedSampleRate = sporalia::defaultTextureRate;
        loadedPeriod     = sporalia::defaultTextureRate / sporalia::defaultTextureHz;
        sampleFlac.reset();
        usingDefault     = true;
    }

    suspendProcessing (true);
    engine.setSource (std::move (texture), sporalia::defaultTextureRate);
    engine.setSourcePeriod (sporalia::defaultTextureRate / sporalia::defaultTextureHz);
    suspendProcessing (false);
}

/** Rough fundamental of a loaded sample, by autocorrelation.

    Grain alignment needs the source period. For the generated texture it is
    known exactly; for a file we estimate it, and fall back to no alignment
    when the sample is not pitched enough for the estimate to mean anything. */
double SporaliaProcessor::estimateSourcePeriod (const juce::AudioBuffer<float>& buf,
                                                double rate)
{
    const int n = buf.getNumSamples();
    if (n < 4096)
        return 0.0;

    // A window from a quarter of the way in, past any fade or silence.
    const int start = n / 4;
    const int win = juce::jmin (32768, n - start);
    if (win < 4096)
        return 0.0;

    const auto* d = buf.getReadPointer (0) + start;

    const int minLag = (int) (rate / 1200.0);   // up to 1200 Hz
    const int maxLag = (int) (rate / 50.0);     // down to 50 Hz
    if (maxLag >= win)
        return 0.0;

    double best = 0.0;
    int bestLag = 0;

    double energy = 0.0;
    for (int i = 0; i < win; ++i)
        energy += (double) d[i] * d[i];
    if (energy < 1.0e-6)
        return 0.0;

    for (int lag = minLag; lag < maxLag; ++lag)
    {
        double sum = 0.0;
        for (int i = 0; i + lag < win; i += 2)      // every other sample is plenty
            sum += (double) d[i] * d[i + lag];

        if (sum > best)
        {
            best = sum;
            bestLag = lag;
        }
    }

    // Weak periodicity means the sample is not pitched; alignment would snap
    // to a meaningless grid, so report nothing.
    const double normalised = best / (energy * 0.5);
    return normalised > 0.3 ? (double) bestLag : 0.0;
}

bool SporaliaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannels() != 0)
        return false;

    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SporaliaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());

    juce::dsp::ProcessSpec spec { sampleRate,
                                  (juce::uint32) samplesPerBlock,
                                  (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };
    limiter.prepare (spec);
    limiter.setThreshold (-0.5f);
    limiter.setRelease (120.0f);

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    widthSmooth.reset (sampleRate, 0.02);
    widthSmooth.setCurrentAndTargetValue (
        apvts.getRawParameterValue (pid::width)->load() * 0.01f);

    engine.allNotesOff();
}

GrainParams SporaliaProcessor::gatherParams() const
{
    auto get = [this] (const juce::String& id)
    {
        return apvts.getRawParameterValue (id)->load();
    };

    GrainParams p;
    p.position   = get (pid::position);
    p.lengthSec  = get (pid::length);
    p.pitchSt    = get (pid::pitch);
    p.density    = get (pid::density);
    p.sizeMs     = get (pid::size);
    p.pitchVarSt = get (pid::pitchVar);
    p.scatter    = get (pid::scatter);
    p.shape      = get (pid::shape);
    p.feedback   = get (pid::feedback);
    p.stretch    = get (pid::stretch);
    p.mix        = get (pid::mix);
    p.jitter     = get (pid::jitter);
    p.drift      = get (pid::drift);
    p.align      = get (pid::align);
    p.cutoffHz   = get (pid::cutoff);
    p.resonance  = get (pid::resonance);
    p.filterEnv  = get (pid::filterEnv);
    p.keyTrack   = get (pid::keyTrack);
    p.germinate  = get (pid::germinate);
    p.harmony    = get (pid::harmony);
    p.glideSt    = get (pid::glide);
    p.reverse    = get (pid::reverse) > 0.5f;
    p.freeze     = get (pid::freeze)  > 0.5f;
    p.outputGain = juce::Decibels::decibelsToGain (get (pid::output));

    p.midiGated  = get (pid::midiGated) > 0.5f;
    p.rootNote   = (int) get (pid::rootNote);
    p.attackMs   = get (pid::attack);
    p.decayMs    = get (pid::decay);
    p.sustain    = juce::Decibels::decibelsToGain (get (pid::sustain), -60.0f);
    p.releaseSec = get (pid::release);
    return p;
}

void SporaliaProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                      juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const auto params = gatherParams();
    engine.setParams (params);

    if (! params.midiGated)
    {
        // Drone mode: ignore MIDI entirely and render the whole block.
        engine.process (buffer);
    }
    else
    {
        // Render in segments split at each MIDI event, so note timing is
        // sample-accurate rather than quantised to the block size.
        int pos = 0;
        const int numSamples = buffer.getNumSamples();

        for (const auto meta : midi)
        {
            const int eventPos = juce::jlimit (0, numSamples, meta.samplePosition);

            if (eventPos > pos)
            {
                juce::AudioBuffer<float> seg (buffer.getArrayOfWritePointers(),
                                              buffer.getNumChannels(), pos, eventPos - pos);
                engine.process (seg);
                pos = eventPos;
            }

            const auto msg = meta.getMessage();

            if (msg.isNoteOn())
                engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
            else if (msg.isNoteOff())
                engine.noteOff (msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                engine.allNotesOff();
        }

        if (pos < numSamples)
        {
            juce::AudioBuffer<float> seg (buffer.getArrayOfWritePointers(),
                                          buffer.getNumChannels(), pos, numSamples - pos);
            engine.process (seg);
        }
    }

    // Space. A granular instrument with no room around it sounds like a
    // sampler being scrubbed; a little reverb is what makes grains read as
    // one sound rather than a stream of fragments.
    {
        juce::Reverb::Parameters rp;
        const float mix = apvts.getRawParameterValue ("reverbmix")->load();
        rp.roomSize  = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("reverbsize")->load());
        rp.damping   = 0.42f;
        rp.width     = 1.0f;
        rp.wetLevel  = mix;
        rp.dryLevel  = 1.0f - mix * 0.6f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);

        if (buffer.getNumChannels() >= 2)
            reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1),
                                  buffer.getNumSamples());
        else if (buffer.getNumChannels() == 1)
            reverb.processMono (buffer.getWritePointer (0), buffer.getNumSamples());
    }

    // Width, before the limiter so that the limiter sees what leaves the
    // plugin. Equal-power either side of unity would make the knob change
    // loudness as well as width; this keeps the mid untouched and scales
    // only the side, so 100 is a true bypass and 0 is a true mono sum.
    if (buffer.getNumChannels() >= 2)
    {
        widthSmooth.setTargetValue (
            apvts.getRawParameterValue (pid::width)->load() * 0.01f);

        if (widthSmooth.isSmoothing() || widthSmooth.getTargetValue() < 1.0f)
        {
            auto* l = buffer.getWritePointer (0);
            auto* r = buffer.getWritePointer (1);

            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const float w    = widthSmooth.getNextValue();
                const float mid  = (l[i] + r[i]) * 0.5f;
                const float side = (l[i] - r[i]) * 0.5f * w;

                l[i] = mid + side;
                r[i] = mid - side;
            }
        }
        else
        {
            widthSmooth.skip (buffer.getNumSamples());
        }
    }

    juce::dsp::AudioBlock<float> block (buffer);
    limiter.process (juce::dsp::ProcessContextReplacing<float> (block));
}

bool SporaliaProcessor::loadSampleFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return false;

    const int numSamples = (int) juce::jmin (reader->lengthInSamples,
                                             sourceSampleLimit (reader->sampleRate));
    if (numSamples <= 0 || reader->numChannels == 0)
        return false;

    juce::AudioBuffer<float> loaded ((int) reader->numChannels, numSamples);
    reader->read (&loaded, 0, numSamples, 0, true, true);

    const double period = estimateSourcePeriod (loaded, reader->sampleRate);

    // Compress it now, once, so that saving a project later is just a copy.
    // If this fails — more than eight channels, a rate FLAC will not take —
    // the plugin still plays the sample and the state still carries its name
    // and path, so a reopened project can at least say what is missing.
    juce::MemoryBlock encoded;
    if (! encodeSampleToFlac (loaded, reader->sampleRate, encoded))
        encoded.reset();

    {
        const juce::ScopedLock sl (sampleLock);
        const juce::ScopedLock dl (displayLock);

        displayBuffer.makeCopyOf (loaded);
        loadedFileName   = file.getFileName();
        sampleName       = file.getFileName();
        loadedFilePath   = file.getFullPathName();
        loadedSampleRate = reader->sampleRate;
        loadedPeriod     = period;
        sampleFlac       = std::move (encoded);
        usingDefault     = false;
    }

    suspendProcessing (true);
    engine.setSource (std::move (loaded), reader->sampleRate);
    engine.setSourcePeriod (period);
    suspendProcessing (false);

    return true;
}

int SporaliaProcessor::getNumPrograms()
{
    return (int) sporalia::factoryPresets().size();
}

const juce::String SporaliaProcessor::getProgramName (int index)
{
    const auto& bank = sporalia::factoryPresets();
    if (juce::isPositiveAndBelow (index, (int) bank.size()))
        return bank[(size_t) index].name;
    return {};
}

void SporaliaProcessor::setCurrentProgram (int index)
{
    const auto& bank = sporalia::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) bank.size()))
        return;

    currentProgram = index;

    {
        // A factory preset is not one of the user's own sounds, so the header
        // must stop claiming one.
        const juce::ScopedLock sl (sampleLock);
        currentUserPreset = {};
        userPresetParams  = {};
    }

    sporalia::applyPreset (apvts, bank[(size_t) index]);

    // Frozen presets read from a fixed spot; park the playhead there so the
    // same preset gives the same sound every time it is recalled.
    engine.resetPlayhead();

    presetChangeCount.fetch_add (1);
    updateHostDisplay();
}

juce::ValueTree SporaliaProcessor::buildStateTree()
{
    auto state = apvts.copyState();
    if (! state.isValid())
        return {};

    // Remember which preset was showing, so the browser does not come back
    // reading the wrong name after a session reload.
    state.setProperty ("currentProgram", currentProgram, nullptr);

    {
        const juce::ScopedLock sl (sampleLock);
        state.setProperty ("userPreset", currentUserPreset, nullptr);
    }

    // The sample travels with the session. Parameters alone used to restore
    // fine while the sound did not: a reopened project fell back to the
    // generated texture without a word, and every position-dependent setting
    // then pointed into material the user had never chosen.
    state.removeChild (state.getChildWithName (sampleTag), nullptr);

    {
        const juce::ScopedLock sl (sampleLock);

        // Written whenever a user sample belongs to this instance, even if its
        // audio is missing or was never encodable: a name and a path are worth
        // more than silence about it.
        if (hasUserSample())
        {
            juce::ValueTree sample (sampleTag);
            sample.setProperty ("name",   sampleName, nullptr);
            sample.setProperty ("path",   loadedFilePath, nullptr);
            sample.setProperty ("rate",   loadedSampleRate, nullptr);
            sample.setProperty ("period", loadedPeriod, nullptr);

            if (sampleFlac.getSize() > 0)
            {
                // The checksum is what tells damaged audio apart from audio
                // that merely decodes to silence: FLAC hands back zeros for a
                // broken frame without complaining.
                sample.setProperty ("hash", checksumOf (sampleFlac), nullptr);
                sample.setProperty ("flac", sampleFlac.toBase64Encoding(), nullptr);
            }

            state.appendChild (sample, nullptr);
        }
    }

    return state;
}

void SporaliaProcessor::applyStateTree (juce::ValueTree tree)
{
    if (! tree.isValid())
        return;

    // Lift the sample out before the tree reaches the APVTS: the parameter
    // state has no business carrying megabytes of audio around for the rest
    // of the session, and a stale copy there would be written out again on
    // the next save.
    auto sample = tree.getChildWithName (sampleTag);
    if (sample.isValid())
        tree.removeChild (sample, nullptr);

    apvts.replaceState (tree);

    currentProgram = (int) tree.getProperty ("currentProgram", currentProgram);

    const auto preset = tree.getProperty ("userPreset", juce::String()).toString();

    // The values as they arrived, so the header can tell later whether the
    // sound has been moved away from them. Copied before the lock is taken:
    // this is the one place the two locks would otherwise nest.
    auto arrived = preset.isNotEmpty() ? apvts.copyState().createCopy() : juce::ValueTree();

    {
        const juce::ScopedLock sl (sampleLock);
        currentUserPreset = preset;
        userPresetParams  = std::move (arrived);
    }

    restoreSampleFromState (sample);

    presetChangeCount.fetch_add (1);
}

void SporaliaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = buildStateTree();
    if (! state.isValid())
        return;

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SporaliaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    applyStateTree (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
// User presets
//==============================================================================

bool SporaliaProcessor::saveUserPreset (const juce::String& name)
{
    const auto clean = sporalia::sanitisePresetName (name);
    const auto file  = sporalia::userPresetFile (clean);

    if (clean.isEmpty() || file == juce::File())
        return false;

    auto state = buildStateTree();
    if (! state.isValid())
        return false;

    // The preset carries its own name, so a file copied between machines
    // still knows what it is called.
    state.setProperty ("userPreset", clean, nullptr);

    auto xml = state.createXml();
    if (xml == nullptr)
        return false;

    juce::MemoryBlock data;
    copyXmlToBinary (*xml, data);

    // Through a temporary: a preset carrying a sample is big enough that a
    // crash mid-write would otherwise leave a half-preset behind, and the
    // half it keeps would be the one that still loads.
    juce::TemporaryFile temp (file);
    if (! temp.getFile().replaceWithData (data.getData(), data.getSize())
        || ! temp.overwriteTargetFileWithTemporary())
        return false;

    auto saved = apvts.copyState().createCopy();

    {
        const juce::ScopedLock sl (sampleLock);
        currentUserPreset = clean;
        userPresetParams  = std::move (saved);
    }

    presetChangeCount.fetch_add (1);
    updateHostDisplay();
    return true;
}

bool SporaliaProcessor::loadUserPreset (const juce::String& name)
{
    const auto clean = sporalia::sanitisePresetName (name);
    const auto file  = sporalia::userPresetFile (clean);

    if (file == juce::File() || ! file.existsAsFile())
        return false;

    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
        return false;

    std::unique_ptr<juce::XmlElement> xml (
        getXmlFromBinary (data.getData(), (int) data.getSize()));

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid())
        return false;

    // The file's name wins over whatever is written inside it: that is what
    // the user clicked on, and renaming a file is a reasonable thing to do.
    tree.setProperty ("userPreset", clean, nullptr);

    applyStateTree (tree);
    updateHostDisplay();
    return true;
}

bool SporaliaProcessor::deleteUserPreset (const juce::String& name)
{
    const auto clean = sporalia::sanitisePresetName (name);
    const auto file  = sporalia::userPresetFile (clean);

    if (file == juce::File() || ! file.existsAsFile())
        return false;

    if (! file.moveToTrash() && ! file.deleteFile())
        return false;

    const juce::ScopedLock sl (sampleLock);
    if (currentUserPreset == clean)
    {
        // The sound stays exactly as it is; only the name it was filed under
        // is gone, and the header should stop pretending otherwise.
        currentUserPreset = {};
        userPresetParams  = {};
    }

    return true;
}

juce::String SporaliaProcessor::getCurrentPresetName() const
{
    {
        const juce::ScopedLock sl (sampleLock);
        if (currentUserPreset.isNotEmpty())
            return currentUserPreset;
    }

    const auto& bank = sporalia::factoryPresets();
    return juce::isPositiveAndBelow (currentProgram, (int) bank.size())
         ? juce::String (bank[(size_t) currentProgram].name)
         : juce::String ("-");
}

bool SporaliaProcessor::isCurrentSoundEdited() const
{
    juce::ValueTree saved;

    {
        const juce::ScopedLock sl (sampleLock);
        if (currentUserPreset.isEmpty())
        {
            const auto& bank = sporalia::factoryPresets();
            if (! juce::isPositiveAndBelow (currentProgram, (int) bank.size()))
                return false;

            return ! sporalia::matchesPreset (apvts, bank[(size_t) currentProgram]);
        }

        saved = userPresetParams;
    }

    if (! saved.isValid())
        return false;

    // Compare parameter by parameter rather than tree against tree: the APVTS
    // writes more into its state than the values, and none of the rest means
    // the sound has changed.
    for (int i = 0; i < saved.getNumChildren(); ++i)
    {
        const auto child = saved.getChild (i);
        const auto id = child.getProperty ("id").toString();

        // OUTPUT is the user's trim and WIDTH is how they are listening;
        // neither belongs to the sound a factory preset describes.
        if (id.isEmpty() || id == "output" || id == "width")
            continue;

        if (auto* current = apvts.getRawParameterValue (id))
        {
            const float was = (float) child.getProperty ("value");
            const float now = current->load();

            if (std::abs (now - was) > 1.0e-4f * juce::jmax (1.0f, std::abs (was)))
                return true;
        }
    }

    return false;
}

void SporaliaProcessor::restoreSampleFromState (const juce::ValueTree& sample)
{
    if (! sample.isValid())
    {
        // No sample in the state means the generated texture was loaded when
        // it was saved. Go back to it, in case this instance is holding a
        // sample from whatever was open before — including one whose audio
        // was missing, which leaves a name behind but plays the texture.
        if (hasUserSample() || ! usingDefault)
            loadDefaultTexture();

        return;
    }

    juce::MemoryBlock flac;
    if (! flac.fromBase64Encoding (sample.getProperty ("flac").toString()))
        flac.reset();

    // A checksum mismatch means the bytes changed on their way here. Decoding
    // them anyway would hand back part silence and present it as the user's
    // sample. States written before this property existed carry no checksum,
    // and are taken at face value.
    const auto storedHash = sample.getProperty ("hash").toString();
    const bool intact = storedHash.isEmpty() || flac.getSize() == 0
                     || checksumOf (flac) == storedHash;

    juce::AudioBuffer<float> restored;
    double rate = (double) sample.getProperty ("rate", 0.0);

    if (! intact || ! decodeFlacToBuffer (flac, restored, rate))
    {
        // Missing, truncated or corrupt audio. Something has to sound, so the
        // texture comes back, but the label says which file is gone rather
        // than passing the texture off as the user's own sound — and the
        // payload is kept, so saving the project again does not erase what is
        // left of it.
        const auto name = sample.getProperty ("name").toString();

        loadDefaultTexture();

        const juce::ScopedLock sl (sampleLock);
        sampleName       = name;
        loadedFilePath   = sample.getProperty ("path").toString();
        loadedFileName   = (name.isNotEmpty() ? name
                                              : juce::File::createFileWithoutCheckingPath (loadedFilePath).getFileName())
                         + "  (not restored)";
        loadedSampleRate = (double) sample.getProperty ("rate", 0.0);
        loadedPeriod     = (double) sample.getProperty ("period", 0.0);
        sampleFlac       = flac;
        return;
    }

    const double period = sample.hasProperty ("period")
                        ? (double) sample.getProperty ("period")
                        : estimateSourcePeriod (restored, rate);

    {
        const juce::ScopedLock sl (sampleLock);
        const juce::ScopedLock dl (displayLock);

        displayBuffer.makeCopyOf (restored);

        loadedFilePath = sample.getProperty ("path").toString();
        sampleName     = sample.getProperty ("name").toString();
        if (sampleName.isEmpty())
            sampleName = juce::File::createFileWithoutCheckingPath (loadedFilePath).getFileName();
        loadedFileName = sampleName;

        loadedSampleRate = rate;
        loadedPeriod     = period;
        sampleFlac       = flac;   // ready for the next save, no re-encode needed
        usingDefault     = false;
    }

    suspendProcessing (true);
    engine.setSource (std::move (restored), rate);
    engine.setSourcePeriod (period);
    suspendProcessing (false);
}

juce::AudioProcessorEditor* SporaliaProcessor::createEditor()
{
    return new SporaliaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SporaliaProcessor();
}
