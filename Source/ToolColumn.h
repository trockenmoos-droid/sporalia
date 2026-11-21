#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Tools.h"
#include "LookAndFeel.h"

/** One row in the column: procedural glyph + name + subtitle. */
class ToolButton : public juce::Component
{
public:
    explicit ToolButton (const ToolSpec& s);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }
    void mouseDown  (const juce::MouseEvent&) override { if (onClicked) onClicked(); }

    void setArmed (bool shouldBeArmed) { armed = shouldBeArmed; repaint(); }
    void setLatched (bool shouldBeLatched) { latched = shouldBeLatched; repaint(); }

    std::function<void()> onClicked;

private:
    void drawGlyph (juce::Graphics&, juce::Rectangle<float>, float alpha) const;

    const ToolSpec& spec;
    bool armed = false, latched = false, hovered = false;
};

class ToolColumn : public juce::Component
{
public:
    ToolColumn();

    void resized() override;
    void paint (juce::Graphics&) override;

    Tool getArmedTool() const noexcept { return armedTool; }
    void setArmedTool (Tool t);
    void setSleepLatched (bool latched);

    /** Fired when an armable tool is selected. */
    std::function<void (Tool)> onToolArmed;
    /** Fired when SLEEP is clicked. */
    std::function<void()> onSleepToggled;

private:
    std::vector<std::unique_ptr<ToolButton>> buttons;
    Tool armedTool = Tool::gather;
};
