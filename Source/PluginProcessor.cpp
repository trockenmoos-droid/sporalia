#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DefaultTexture.h"
#include "Presets.h"


using APVTS = juce::AudioProcessorValueTreeState;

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

    displayBuffer.makeCopyOf (texture);
    loadedFileName = sporalia::defaultTextureName();
    usingDefault   = true;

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

    juce::dsp::AudioBlock<float> block (buffer);
    limiter.process (juce::dsp::ProcessContextReplacing<float> (block));
}

bool SporaliaProcessor::loadSampleFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return false;

    const int numSamples = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (60 * 192000));

    juce::AudioBuffer<float> loaded ((int) reader->numChannels, numSamples);
    reader->read (&loaded, 0, numSamples, 0, true, true);

    displayBuffer.makeCopyOf (loaded);
    loadedFileName = file.getFileName();
    usingDefault   = false;

    const double period = estimateSourcePeriod (displayBuffer, reader->sampleRate);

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
    sporalia::applyPreset (apvts, bank[(size_t) index]);

    // Frozen presets read from a fixed spot; park the playhead there so the
    // same preset gives the same sound every time it is recalled.
    engine.resetPlayhead();

    presetChangeCount.fetch_add (1);
    updateHostDisplay();
}

void SporaliaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (! state.isValid())
        return;

    // Remember which preset was showing, so the browser does not come back
    // reading the wrong name after a session reload.
    state.setProperty ("currentProgram", currentProgram, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SporaliaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (tree);

    currentProgram = (int) tree.getProperty ("currentProgram", currentProgram);
    presetChangeCount.fetch_add (1);
}

juce::AudioProcessorEditor* SporaliaProcessor::createEditor()
{
    return new SporaliaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SporaliaProcessor();
}
