#include "LookAndFeel.h"

SporeLookAndFeel::SporeLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, spore::bg);
    setColour (juce::Label::textColourId,                 spore::text);
    setColour (juce::Slider::textBoxTextColourId,         spore::text);
    setColour (juce::Slider::textBoxOutlineColourId,      juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId,         spore::dim);
    setColour (juce::TextButton::textColourOnId,          spore::accent);
    setColour (juce::PopupMenu::backgroundColourId,       spore::panel);
}

void SporeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float startAngle, float endAngle,
                                         juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float angle  = startAngle + sliderPos * (endAngle - startAngle);

    // faint outer ring
    g.setColour (spore::line);
    g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre), 1.0f);

    // value arc
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    g.setColour (spore::accent.withAlpha (0.85f));
    g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    // spore scatter: density of dots follows the value
    juce::Random rng ((int) (s.getName().hashCode() ^ 0x5eed));
    const int dots = 26;
    for (int i = 0; i < dots; ++i)
    {
        const float t = rng.nextFloat();
        const float a = startAngle + t * (endAngle - startAngle);
        const float rr = radius * (0.35f + rng.nextFloat() * 0.55f);
        const float alpha = (t <= sliderPos ? 0.55f : 0.10f) * (0.4f + rng.nextFloat() * 0.6f);

        g.setColour (spore::accent.withAlpha (alpha));
        g.fillEllipse (centre.x + std::sin (a) * rr - 1.0f,
                       centre.y - std::cos (a) * rr - 1.0f,
                       2.0f, 2.0f);
    }

    // indicator
    g.setColour (spore::accent);
    g.fillEllipse (centre.x + std::sin (angle) * radius - 2.5f,
                   centre.y - std::cos (angle) * radius - 2.5f,
                   5.0f, 5.0f);
}

void SporeLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) height * 0.5f;

    g.setColour (spore::line);
    g.drawLine ((float) x, cy, (float) (x + width), cy, 1.0f);

    g.setColour (spore::accent.withAlpha (0.7f));
    g.drawLine ((float) x, cy, sliderPos, cy, 1.4f);

    g.setColour (spore::accent);
    g.fillEllipse (sliderPos - 4.0f, cy - 4.0f, 8.0f, 8.0f);
}

void SporeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                             const juce::Colour&,
                                             bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? spore::accentSft : spore::panel);
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (highlighted || down ? spore::accent : spore::line);
    g.drawRoundedRectangle (r, 2.0f, 1.0f);
}
