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
    bool isUsingDefaultTexture() const noexcept { return usingDefault; }

    /** Bumped every time a preset is applied, so the editor can notice a
        change made by the host or by another window without polling values. */
    int getPresetChangeCount() const noexcept { return presetChangeCount.load(); }

    juce::AudioProcessorValueTreeState apvts;
    GranularEngine engine;

    juce::String  getLoadedFileName() const  { return loadedFileName; }
    const juce::AudioBuffer<float>& getSourceForDisplay() const { return displayBuffer; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    GrainParams gatherParams() const;

    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> displayBuffer;
    juce::String loadedFileName;
    bool usingDefault = true;
    int  currentProgram = 8;   // "forest floor drift": the factory defaults
    std::atomic<int> presetChangeCount { 0 };
    juce::dsp::Limiter<float> limiter;
    juce::Reverb reverb;

    static double estimateSourcePeriod (const juce::AudioBuffer<float>&, double rate);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SporaliaProcessor)
};
