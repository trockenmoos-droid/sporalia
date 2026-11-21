#include "ToolColumn.h"

//==============================================================================
ToolButton::ToolButton (const ToolSpec& s) : spec (s) {}

void ToolButton::drawGlyph (juce::Graphics& g, juce::Rectangle<float> r, float alpha) const
{
    const auto c  = r.getCentre();
    const float R = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

    // Seeded per tool so the glyph is stable across repaints.
    juce::Random rng ((int) spec.tool * 7919 + 13);

    auto dot = [&g] (float x, float y, float d, float a, juce::Colour col)
    {
        g.setColour (col.withAlpha (juce::jlimit (0.0f, 1.0f, a)));
        g.fillEllipse (x - d * 0.5f, y - d * 0.5f, d, d);
    };

    const auto pale = spore::text;
    const auto lime = spore::accent;

    switch (spec.tool)
    {
        case Tool::gather:
            // particles pulled in toward a bright core
            for (int i = 0; i < 22; ++i)
            {
                const float a  = rng.nextFloat() * juce::MathConstants<float>::twoPi;
                const float rr = R * (0.25f + rng.nextFloat() * 0.75f);
                dot (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr,
                     1.2f + rng.nextFloat(), alpha * (1.0f - rr / R * 0.6f), pale);
            }
            dot (c.x, c.y, 5.0f, alpha, lime);
            break;

        case Tool::bloom:
            // radiating spokes ending in spores
            g.setColour (pale.withAlpha (alpha * 0.5f));
            for (int i = 0; i < 14; ++i)
            {
                const float a = (float) i / 14.0f * juce::MathConstants<float>::twoPi;
                const float rr = R * (0.6f + rng.nextFloat() * 0.4f);
                g.drawLine (c.x, c.y, c.x + std::cos (a) * rr, c.y + std::sin (a) * rr, 0.7f);
                dot (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr, 2.2f, alpha, lime);
            }
            dot (c.x, c.y, 3.0f, alpha * 0.9f, lime);
            break;

        case Tool::drift:
            // vertical motion streaks, leaning
            for (int i = 0; i < 7; ++i)
            {
                const float x = r.getX() + r.getWidth() * (0.15f + 0.12f * (float) i);
                juce::Path p;
                p.startNewSubPath (x, r.getBottom() - 2.0f);
                for (float t = 0.0f; t <= 1.0f; t += 0.2f)
                    p.lineTo (x + std::sin (t * 6.0f + (float) i) * 2.5f,
                              juce::jmap (t, r.getBottom() - 2.0f, r.getY() + 2.0f));

                g.setColour (pale.withAlpha (alpha * (0.25f + rng.nextFloat() * 0.5f)));
                g.strokePath (p, juce::PathStrokeType (0.8f));
            }
            break;

        case Tool::melt:
            // cluster up top, drips falling away
            for (int i = 0; i < 12; ++i)
                dot (c.x + (rng.nextFloat() - 0.5f) * R * 1.6f,
                     r.getY() + 3.0f + rng.nextFloat() * R * 0.5f,
                     1.6f + rng.nextFloat(), alpha * 0.85f, pale);

            g.setColour (lime.withAlpha (alpha * 0.55f));
            for (int i = 0; i < 5; ++i)
            {
                const float x = c.x + (rng.nextFloat() - 0.5f) * R * 1.4f;
                const float y0 = c.y - R * 0.2f;
                const float y1 = y0 + R * (0.5f + rng.nextFloat() * 0.8f);
                g.drawLine (x, y0, x, y1, 0.8f);
                dot (x, y1, 2.0f, alpha * 0.8f, lime);
            }
            break;

        case Tool::erode:
            // uneven, thinning scatter
            for (int i = 0; i < 34; ++i)
            {
                const float x = r.getX() + rng.nextFloat() * r.getWidth();
                const float y = r.getY() + rng.nextFloat() * r.getHeight();
                const float fade = 1.0f - (x - r.getX()) / r.getWidth();
                dot (x, y, 1.0f + rng.nextFloat() * 1.4f, alpha * fade * 0.9f, pale);
            }
            break;

        case Tool::germinate:
        {
            // branching root system growing downward
            g.setColour (pale.withAlpha (alpha * 0.6f));
            std::function<void (float, float, float, float, int)> branch =
                [&] (float x, float y, float ang, float len, int depth)
                {
                    if (depth <= 0 || len < 2.0f)
                        return;
                    const float x2 = x + std::cos (ang) * len;
                    const float y2 = y + std::sin (ang) * len;
                    g.drawLine (x, y, x2, y2, 0.7f);
                    branch (x2, y2, ang - 0.5f - rng.nextFloat() * 0.3f, len * 0.65f, depth - 1);
                    branch (x2, y2, ang + 0.5f + rng.nextFloat() * 0.3f, len * 0.65f, depth - 1);
                };
            branch (c.x, r.getBottom() - 2.0f, -juce::MathConstants<float>::halfPi, R * 0.8f, 4);
            dot (c.x, r.getBottom() - 2.0f, 2.5f, alpha, lime);
            break;
        }

        case Tool::dissolve:
            // dense core dispersing outward
            for (int i = 0; i < 40; ++i)
            {
                const float a  = rng.nextFloat() * juce::MathConstants<float>::twoPi;
                const float rr = R * std::pow (rng.nextFloat(), 0.6f);
                dot (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr,
                     1.0f + rng.nextFloat() * 1.2f,
                     alpha * (1.0f - rr / R) * 0.95f, i % 5 == 0 ? lime : pale);
            }
            break;

        case Tool::sleep:
            // six-fold crystal
            g.setColour (pale.withAlpha (alpha * 0.85f));
            for (int i = 0; i < 6; ++i)
            {
                const float a = (float) i / 6.0f * juce::MathConstants<float>::twoPi;
                const float ex = c.x + std::cos (a) * R * 0.9f;
                const float ey = c.y + std::sin (a) * R * 0.9f;
                g.drawLine (c.x, c.y, ex, ey, 0.9f);

                for (int b = 1; b <= 2; ++b)
                {
                    const float t = 0.4f + 0.25f * (float) b;
                    const float bx = c.x + std::cos (a) * R * 0.9f * t;
                    const float by = c.y + std::sin (a) * R * 0.9f * t;
                    const float bl = R * 0.22f;
                    g.drawLine (bx, by, bx + std::cos (a - 0.9f) * bl,
                                by + std::sin (a - 0.9f) * bl, 0.7f);
                    g.drawLine (bx, by, bx + std::cos (a + 0.9f) * bl,
                                by + std::sin (a + 0.9f) * bl, 0.7f);
                }
            }
            break;

        case Tool::count:
            break;
    }
}

void ToolButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    const bool lit = armed || latched;

    if (lit)
    {
        g.setColour (spore::accent.withAlpha (0.10f));
        g.fillRoundedRectangle (r.reduced (2.0f), 3.0f);
        g.setColour (spore::accent.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (2.0f), 3.0f, 1.0f);
    }
    else if (hovered)
    {
        g.setColour (spore::line.withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (2.0f), 3.0f, 1.0f);
    }

    auto glyphArea = r.removeFromLeft (r.getHeight()).reduced (7.0f);
    drawGlyph (g, glyphArea, lit ? 1.0f : (hovered ? 0.8f : 0.55f));

    auto textArea = r.reduced (8.0f, 6.0f);

    g.setColour (lit ? spore::accent : spore::text.withAlpha (hovered ? 0.95f : 0.75f));
    g.setFont (juce::Font (juce::FontOptions { 11.0f }).withExtraKerningFactor (0.22f));
    g.drawText (spec.name, textArea.removeFromTop (textArea.getHeight() * 0.55f),
                juce::Justification::centredLeft, false);

    g.setColour (spore::dim.withAlpha (lit ? 0.9f : 0.6f));
    g.setFont (juce::Font (juce::FontOptions { 9.5f }).withExtraKerningFactor (0.1f));
    g.drawText (spec.subtitle, textArea, juce::Justification::centredLeft, false);
}

//==============================================================================
ToolColumn::ToolColumn()
{
    for (const auto& spec : toolSpecs())
    {
        auto b = std::make_unique<ToolButton> (spec);
        const Tool t = spec.tool;
        const bool isToggle = spec.isToggle;

        b->onClicked = [this, t, isToggle]
        {
            if (isToggle)
            {
                if (onSleepToggled)
                    onSleepToggled();
            }
            else
            {
                setArmedTool (t);
                if (onToolArmed)
                    onToolArmed (t);
            }
        };

        b->setArmed (spec.tool == armedTool);
        addAndMakeVisible (*b);
        buttons.push_back (std::move (b));
    }
}

void ToolColumn::setArmedTool (Tool t)
{
    armedTool = t;
    for (size_t i = 0; i < buttons.size(); ++i)
        if (! toolSpecs()[i].isToggle)
            buttons[i]->setArmed (toolSpecs()[i].tool == t);
}

void ToolColumn::setSleepLatched (bool latched)
{
    for (size_t i = 0; i < buttons.size(); ++i)
        if (toolSpecs()[i].isToggle)
            buttons[i]->setLatched (latched);
}

void ToolColumn::paint (juce::Graphics& g)
{
    g.setColour (spore::line);
    g.drawVerticalLine (0, 4.0f, (float) getHeight() - 4.0f);
}

void ToolColumn::resized()
{
    auto r = getLocalBounds().reduced (6, 4);
    const int h = juce::jmax (34, r.getHeight() / (int) buttons.size());

    for (auto& b : buttons)
        b->setBounds (r.removeFromTop (h));
}
