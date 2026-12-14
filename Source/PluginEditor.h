#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"
#include "ToolColumn.h"
#include "Tools.h"
#include "Presets.h"

/** A single spore particle drifting in the central display. */
struct Spore
{
    float x = 0.0f, y = 0.0f, vx = 0.0f, vy = 0.0f, r = 2.0f, life = 1.0f, alpha = 1.0f;
};

/** The animated centre panel. Doubles as the gesture surface for the tool
    column: with a tool armed, dragging here steers engine parameters. */
class SporeField : public juce::Component,
                   private juce::Timer
{
public:
    explicit SporeField (SporaliaProcessor& p);

    void paint (juce::Graphics&) override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setArmedTool (Tool t) { armed = t; repaint(); }

private:
    void timerCallback() override;

    void beginGesture();
    void applyGesture (const juce::MouseEvent&);
    void endGesture();

    juce::RangedAudioParameter* param (const char* id) const;
    void setNormalised (const char* id, float v);

    SporaliaProcessor& proc;
    std::vector<Spore> spores;
    juce::Random rng;

    Tool armed = Tool::gather;

    // gesture state
    bool  dragging = false;
    juce::Point<float> dragStart, dragNow, hoverPos;
    bool  showCursor = false;
    float snapPrimary = 0.0f, snapSecondary = 0.0f;
    std::vector<std::pair<juce::String, float>> meltSnapshot;  // id -> normalised
    std::vector<float> meltDirections;
    juce::String readout;
    float playheadX = 0.0f;   // smoothed, for the read-position indicator
};

/** Waveform strip along the bottom with a moving playhead. */
class WaveStrip : public juce::Component,
                  private juce::Timer
{
public:
    explicit WaveStrip (SporaliaProcessor& p);
    void paint (juce::Graphics&) override;
    void rebuild();

private:
    void timerCallback() override { repaint(); }

    SporaliaProcessor& proc;
    juce::Path outline;
    int cachedSamples = 0;
};

class SporaliaEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit SporaliaEditor (SporaliaProcessor&);
    ~SporaliaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  caption;
        std::unique_ptr<SliderAttach> attach;
    };

    void timerCallback() override;

    Knob& addKnob (const juce::String& paramID, const juce::String& caption,
                   juce::Slider::SliderStyle style, const juce::String& suffix);

    void openFileChooser();
    void toggleSleep();

    /** Writes the loaded sample's name under the title, with its full path on
        hover. After a project reload the path is the only trace of where the
        sound came from, so it is worth showing. */
    void refreshFileLabel();

    void showPresetMenu();

    /** Asks for a name and saves the current sound under it, after asking
        again if that would replace one. */
    void askToSavePreset();
    void savePresetNamed (const juce::String& name, bool confirmedReplace);
    void askToDeletePreset (const juce::String& name);

    void stepPreset (int delta);
    void refreshPresetName();
    void updatePresetEditedMark();

    SporaliaProcessor& proc;
    SporeLookAndFeel lnf;

    // Without one of these the setTooltip calls in here go nowhere.
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<std::unique_ptr<Knob>> macroKnobs;   // bottom row
    std::vector<std::unique_ptr<Knob>> envKnobs;     // grain envelope row
    std::unique_ptr<Knob> position, length, pitch, jitter, rootNote;

    juce::TextButton loadButton { "load sample" };
    juce::TextButton prevPresetButton { "<" }, nextPresetButton { ">" };
    juce::TextButton presetButton;
    int  lastPresetCount = -1;
    bool showingEdited = false;
    juce::TextButton reverseButton { "direction" };
    juce::TextButton gateButton { "midi gate" };
    juce::Label voiceLabel;
    juce::Label fileLabel, titleLabel, subtitleLabel, presetLabel, footerLabel;

    std::unique_ptr<ButtonAttach> reverseAttach, gateAttach;

    SporeField field;
    WaveStrip  strip;
    ToolColumn tools;

    std::unique_ptr<juce::FileChooser> chooser;

    // Owned rather than self-deleting, so it cannot outlive the look and feel
    // it draws itself with — which is a member of this editor.
    std::unique_ptr<juce::AlertWindow> dialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SporaliaEditor)
};
