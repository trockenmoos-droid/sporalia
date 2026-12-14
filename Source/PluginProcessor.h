#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "GranularEngine.h"

class SporaliaProcessor : public juce::AudioProcessor
{
public:
    SporaliaProcessor();
    ~SporaliaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Sporalia"; }
    bool acceptsMidi()  const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** Loads a sample from disk into the engine. Safe to call from the UI. */
    bool loadSampleFile (const juce::File& file);

    /** Installs the generated startup texture, so the plugin sounds without
        a file being picked first. Also used to get back to it. */
    void loadDefaultTexture();

    /** True while the generated texture is loaded rather than a user file. */
    bool isUsingDefaultTexture() const noexcept
    {
        const juce::ScopedLock sl (sampleLock);
        return usingDefault;
    }

    /** Bumped every time a preset is applied, so the editor can notice a
        change made by the host or by another window without polling values. */
    int getPresetChangeCount() const noexcept { return presetChangeCount.load(); }

    juce::AudioProcessorValueTreeState apvts;
    GranularEngine engine;

    juce::String  getLoadedFileName() const
    {
        const juce::ScopedLock sl (sampleLock);
        return loadedFileName;
    }

    /** Where the loaded sample came from, as a label for the editor. Kept in
        the session state alongside the audio, so a reopened project can say
        which file the sound started life as. Empty for the generated texture. */
    juce::String  getLoadedFilePath() const
    {
        const juce::ScopedLock sl (sampleLock);
        return loadedFilePath;
    }

    const juce::AudioBuffer<float>& getSourceForDisplay() const { return displayBuffer; }

    /** Held while the display buffer is read or replaced. A host may restore
        a state from its own thread while the editor is drawing. */
    const juce::CriticalSection& getDisplayLock() const noexcept { return displayLock; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    GrainParams gatherParams() const;

    /** Puts back the sample carried in a session state. An invalid tree means
        the state holds no sample, which is the generated texture. */
    void restoreSampleFromState (const juce::ValueTree& sample);

    /** True when a user sample belongs to this instance, whether or not its
        audio could be restored. Such an instance still has something to say
        when the host saves it: at the very least the name and the path. */
    bool hasUserSample() const noexcept
    {
        return sampleName.isNotEmpty() || loadedFilePath.isNotEmpty();
    }

    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> displayBuffer;
    juce::String loadedFileName;   // as shown in the editor; may be marked up
    juce::String sampleName;       // as written to the state; the bare name
    juce::String loadedFilePath;
    double loadedSampleRate = 0.0;
    double loadedPeriod     = 0.0;

    // The user's sample, FLAC-compressed. Encoded once when the file is read
    // and kept so that saving a project is a copy rather than a re-encode.
    // Kept even when it could not be decoded, so that reopening a damaged
    // project and saving it again does not finish the job.
    juce::MemoryBlock sampleFlac;

    // Guards everything above against a host that saves or restores state
    // from a thread of its own while the editor is doing its rounds.
    juce::CriticalSection sampleLock;
    juce::CriticalSection displayLock;

    bool usingDefault = true;
    int  currentProgram = 8;   // "forest floor drift": the factory defaults
    std::atomic<int> presetChangeCount { 0 };
    juce::dsp::Limiter<float> limiter;
    juce::Reverb reverb;

    static double estimateSourcePeriod (const juce::AudioBuffer<float>&, double rate);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SporaliaProcessor)
};
