#include "PluginEditor.h"
#include "UserPresets.h"

// Defined by JUCE in plugin builds; the offline test app links the same
// sources without it.
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"
#endif

//==============================================================================
SporeField::SporeField (SporaliaProcessor& p) : proc (p)
{
    rng.setSeedRandomly();
    spores.resize (420);
    for (auto& s : spores)
        s.life = 0.0f;

    startTimerHz (30);
}

juce::RangedAudioParameter* SporeField::param (const char* id) const
{
    return id == nullptr ? nullptr : proc.apvts.getParameter (id);
}

void SporeField::setNormalised (const char* id, float v)
{
    if (auto* p = param (id))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

void SporeField::beginGesture()
{
    const auto& spec = toolSpecs()[(size_t) armed];

    if (spec.isRandomiser)
    {
        meltSnapshot.clear();
        meltDirections.clear();

        for (const auto& t : meltTargets())
        {
            if (auto* p = proc.apvts.getParameter (t.first))
            {
                p->beginChangeGesture();
                meltSnapshot.emplace_back (t.first, p->getValue());
                // fixed direction per parameter for this gesture, weighted
                meltDirections.push_back ((rng.nextFloat() * 2.0f - 1.0f) * t.second);
            }
        }
        return;
    }

    if (auto* p = param (spec.primaryParam))   { p->beginChangeGesture(); snapPrimary   = p->getValue(); }
    if (auto* p = param (spec.secondaryParam)) { p->beginChangeGesture(); snapSecondary = p->getValue(); }
}

void SporeField::applyGesture (const juce::MouseEvent& e)
{
    const auto& spec = toolSpecs()[(size_t) armed];
    const auto delta = e.position - dragStart;

    // 300 px of travel covers the full parameter range.
    const float dy = -delta.y / 300.0f;   // upward drag increases
    const float dx =  delta.x / 300.0f;

    if (spec.isRandomiser)
    {
        const float amount = juce::jlimit (0.0f, 1.0f, delta.getDistanceFromOrigin() / 260.0f);

        for (size_t i = 0; i < meltSnapshot.size(); ++i)
            setNormalised (meltSnapshot[i].first.toRawUTF8(),
                           meltSnapshot[i].second + meltDirections[i] * amount);

        readout = "MELT  " + juce::String (juce::roundToInt (amount * 100.0f)) + " %";
        return;
    }

    if (spec.primaryParam != nullptr)
        setNormalised (spec.primaryParam, snapPrimary + dy);

    if (spec.secondaryParam != nullptr)
        setNormalised (spec.secondaryParam,
                       snapSecondary + (spec.invertSecondary ? -dx : dx));

    juce::String r (spec.name);
    if (auto* p = param (spec.primaryParam))
        r += "  " + p->getCurrentValueAsText();
    if (auto* p = param (spec.secondaryParam))
        r += "   /   " + p->getCurrentValueAsText();
    readout = r;
}

void SporeField::endGesture()
{
    const auto& spec = toolSpecs()[(size_t) armed];

    if (spec.isRandomiser)
    {
        for (const auto& s : meltSnapshot)
            if (auto* p = proc.apvts.getParameter (s.first))
                p->endChangeGesture();
        return;
    }

    if (auto* p = param (spec.primaryParam))   p->endChangeGesture();
    if (auto* p = param (spec.secondaryParam)) p->endChangeGesture();
}

void SporeField::mouseDown (const juce::MouseEvent& e)
{
    if (toolSpecs()[(size_t) armed].isToggle)
        return;

    dragging  = true;
    dragStart = e.position;
    dragNow   = e.position;
    beginGesture();
    repaint();
}

void SporeField::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    dragNow = e.position;
    applyGesture (e);
    repaint();
}

void SporeField::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    endGesture();
    dragging = false;
    readout.clear();
    repaint();
}

void SporeField::mouseMove (const juce::MouseEvent& e)
{
    hoverPos = e.position;
    showCursor = true;
    repaint();
}

void SporeField::mouseExit (const juce::MouseEvent&)
{
    showCursor = false;
    repaint();
}

void SporeField::timerCallback()
{
    auto& apvts   = proc.apvts;
    const float density = apvts.getRawParameterValue ("density")->load();
    const float scatter = apvts.getRawParameterValue ("scatter")->load();
    const float sizeMs  = apvts.getRawParameterValue ("size")->load();
    const float driftAm = apvts.getRawParameterValue ("drift")->load();

    const float w = (float) getWidth();
    const float h = (float) getHeight();
    if (w < 2.0f || h < 2.0f)
        return;

    // Smoothed, or the indicator stutters at the 30 Hz repaint rate.
    const float rawPlayhead = proc.engine.getPlayheadNormalised();
    if (std::abs (rawPlayhead - playheadX) > 0.25f)
        playheadX = rawPlayhead;                       // region wrapped: jump
    else
        playheadX += (rawPlayhead - playheadX) * 0.35f;

    const float playX = proc.engine.getPlayheadNormalised() * w;
    const int   toSpawn = juce::roundToInt (juce::jmap (density, 0.0f, 1.0f, 1.0f, 14.0f));

    int spawned = 0;
    for (auto& s : spores)
    {
        if (s.life > 0.0f)
        {
            s.x += s.vx;
            s.y += s.vy;
            s.vy += 0.004f;
            s.life -= 0.006f;
            s.alpha = juce::jlimit (0.0f, 1.0f, std::sin (s.life * juce::MathConstants<float>::pi));

            // GATHER pulls live particles toward the cursor while dragging.
            if (dragging && armed == Tool::gather)
            {
                const float dx = dragNow.x - s.x, dy = dragNow.y - s.y;
                const float d2 = juce::jmax (400.0f, dx * dx + dy * dy);
                s.vx += dx / d2 * 90.0f;
                s.vy += dy / d2 * 90.0f;
            }
            continue;
        }

        if (spawned++ >= toSpawn)
            continue;

        // BLOOM and DISSOLVE spawn from the cursor rather than the playhead.
        const bool atCursor = dragging && (armed == Tool::bloom || armed == Tool::dissolve);
        const float ox = atCursor ? dragNow.x : playX;
        const float oy = atCursor ? dragNow.y : h * (0.45f + rng.nextFloat() * 0.5f);

        s.x    = ox + (rng.nextFloat() - 0.5f) * scatter * w * 0.6f;
        s.y    = oy;
        s.vx   = (rng.nextFloat() - 0.5f) * (0.4f + scatter * 1.8f + driftAm * 1.5f);
        s.vy   = -0.15f - rng.nextFloat() * 0.55f;
        s.r    = 1.0f + rng.nextFloat() * juce::jmap (sizeMs, 5.0f, 2000.0f, 1.5f, 5.0f) * 0.6f;
        s.life = 1.0f;
    }

    repaint();
}

void SporeField::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    juce::ColourGradient grad (juce::Colour (0xff16200f), r.getCentreX(), r.getBottom(),
                               juce::Colour (0xff050704), r.getCentreX(), r.getY(), true);
    g.setGradientFill (grad);
    g.fillRect (r);

    for (const auto& s : spores)
    {
        if (s.life <= 0.0f)
            continue;

        g.setColour (spore::accent.withAlpha (s.alpha * 0.16f));
        g.fillEllipse (s.x - s.r * 2.2f, s.y - s.r * 2.2f, s.r * 4.4f, s.r * 4.4f);

        g.setColour (spore::text.withAlpha (s.alpha * 0.8f));
        g.fillEllipse (s.x - s.r * 0.5f, s.y - s.r * 0.5f, s.r, s.r);
    }

    // Read-position indicator. It used to sit in the middle of the panel
    // showing nothing: a crosshair implies a position, so it should name the
    // one that matters. It now tracks the playhead, and the ring around it
    // is the grain length, so the two things that decide what you hear are
    // visible where the grains appear.
    {
        const float playX = juce::jlimit (r.getX(), r.getRight(),
                                          r.getX() + playheadX * r.getWidth());
        const float cy = r.getCentreY();

        // Grain size maps to the ring, 5 ms to 2 s across a sensible span.
        const float sizeMs = proc.apvts.getRawParameterValue ("size")->load();
        const float ring = juce::jmap (std::sqrt (juce::jlimit (5.0f, 2000.0f, sizeMs)),
                                       std::sqrt (5.0f), std::sqrt (2000.0f),
                                       26.0f, 150.0f);

        const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
        const auto tint = frozen ? spore::accent : spore::text;

        g.setColour (tint.withAlpha (frozen ? 0.5f : 0.3f));
        g.drawEllipse (juce::Rectangle<float> (ring, ring).withCentre ({ playX, cy }), 1.0f);

        g.setColour (tint.withAlpha (0.45f));
        g.drawLine (playX - 10.0f, cy, playX + 10.0f, cy, 1.0f);
        g.drawLine (playX, cy - 10.0f, playX, cy + 10.0f, 1.0f);

        // A faint vertical hairline ties it to the waveform strip below.
        g.setColour (tint.withAlpha (0.12f));
        g.drawLine (playX, r.getY(), playX, r.getBottom(), 1.0f);
    }

    // brush cursor
    if (showCursor || dragging)
    {
        const auto p = dragging ? dragNow : hoverPos;
        g.setColour (spore::accent.withAlpha (dragging ? 0.8f : 0.35f));
        g.drawEllipse (juce::Rectangle<float> (26.0f, 26.0f).withCentre (p), 1.0f);

        if (dragging)
        {
            g.setColour (spore::accent.withAlpha (0.3f));
            g.drawLine (dragStart.x, dragStart.y, dragNow.x, dragNow.y, 1.0f);
            g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (dragStart), 1.0f);
        }
    }

    // armed tool label, bottom left of the field
    g.setColour (spore::dim.withAlpha (0.7f));
    g.setFont (juce::Font (juce::FontOptions { 10.0f }).withExtraKerningFactor (0.25f));
    g.drawText (readout.isNotEmpty() ? readout : juce::String (toolSpecs()[(size_t) armed].name),
                r.reduced (12.0f), juce::Justification::bottomLeft, false);
}

//==============================================================================
WaveStrip::WaveStrip (SporaliaProcessor& p) : proc (p) { startTimerHz (25); }

void WaveStrip::rebuild()
{
    outline.clear();
    const juce::ScopedLock sl (proc.getDisplayLock());
    const auto& buf = proc.getSourceForDisplay();
    cachedSamples = buf.getNumSamples();
    if (cachedSamples < 2 || getWidth() < 2)
        return;

    const float h   = (float) getHeight();
    const float mid = h * 0.5f;
    const int   px  = getWidth();
    const int   step = juce::jmax (1, cachedSamples / px);

    outline.startNewSubPath (0.0f, mid);
    for (int i = 0; i < px; ++i)
    {
        const int start = juce::jlimit (0, cachedSamples - 1, i * step);
        const auto range = buf.findMinMax (0, start, juce::jmin (step, cachedSamples - start));
        outline.lineTo ((float) i, mid - range.getEnd() * mid * 0.95f);
    }
    for (int i = px - 1; i >= 0; --i)
    {
        const int start = juce::jlimit (0, cachedSamples - 1, i * step);
        const auto range = buf.findMinMax (0, start, juce::jmin (step, cachedSamples - start));
        outline.lineTo ((float) i, mid - range.getStart() * mid * 0.95f);
    }
    outline.closeSubPath();
}

void WaveStrip::paint (juce::Graphics& g)
{
    g.fillAll (spore::panel);

    {
        // The lock is recursive, so rebuild() may take it again.
        const juce::ScopedLock sl (proc.getDisplayLock());
        if (outline.isEmpty() || cachedSamples != proc.getSourceForDisplay().getNumSamples())
            rebuild();
    }

    g.setColour (spore::accent.withAlpha (0.55f));
    g.fillPath (outline);

    const float x = proc.engine.getPlayheadNormalised() * (float) getWidth();
    g.setColour (spore::text.withAlpha (0.9f));
    g.drawLine (x, 0.0f, x, (float) getHeight(), 1.0f);
}

//==============================================================================
SporaliaEditor::SporaliaEditor (SporaliaProcessor& p)
    : AudioProcessorEditor (&p), proc (p), field (p), strip (p)
{
    setLookAndFeel (&lnf);

    auto styleLabel = [] (juce::Label& l, const juce::String& t, float size,
                          juce::Colour c, juce::Justification j)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (juce::Font (juce::FontOptions { size }).withExtraKerningFactor (0.25f));
        l.setColour (juce::Label::textColourId, c);
        l.setJustificationType (j);
    };

    styleLabel (titleLabel,    "S P O R A L I A", 17.0f, spore::text, juce::Justification::left);
    styleLabel (subtitleLabel,
                juce::String ("granular instrument\nby trockenmoos\nv")
                    + JucePlugin_VersionString,
                11.0f, spore::dim, juce::Justification::topLeft);
    styleLabel (presetLabel,   "", 15.0f, spore::text, juce::Justification::centred);
    styleLabel (footerLabel,   "DRAG, STIR, SCULPT.\nTHE MOSS REMEMBERS.", 10.0f, spore::dim,
                juce::Justification::right);
    styleLabel (fileLabel, {}, 11.0f, spore::dim, juce::Justification::left);
    styleLabel (voiceLabel, "", 10.0f, spore::dim, juce::Justification::centredRight);
    addAndMakeVisible (voiceLabel);

    for (auto* l : { &titleLabel, &subtitleLabel, &footerLabel, &fileLabel })
        addAndMakeVisible (*l);

    for (auto* b : { &presetButton, &prevPresetButton, &nextPresetButton })
        b->setComponentID (SporeLookAndFeel::flatId);

    presetButton.onClick = [this] { showPresetMenu(); };
    prevPresetButton.onClick = [this] { stepPreset (-1); };
    nextPresetButton.onClick = [this] { stepPreset (1); };
    addAndMakeVisible (presetButton);
    addAndMakeVisible (prevPresetButton);
    addAndMakeVisible (nextPresetButton);
    refreshPresetName();

    addAndMakeVisible (field);
    addAndMakeVisible (strip);
    addAndMakeVisible (tools);

    tools.onToolArmed   = [this] (Tool t) { field.setArmedTool (t); };
    tools.onSleepToggled = [this] { toggleSleep(); };
    tools.setSleepLatched (proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f);

    refreshFileLabel();

    loadButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadButton);

    // Right-click the load button to drop back to the generated texture.
    loadButton.setTooltip ("Click to load a sample. Right-click to return to the generated texture.");

    reverseButton.setClickingTogglesState (true);
    addAndMakeVisible (reverseButton);
    reverseAttach = std::make_unique<ButtonAttach> (proc.apvts, "reverse", reverseButton);

    gateButton.setClickingTogglesState (true);
    addAndMakeVisible (gateButton);
    gateAttach = std::make_unique<ButtonAttach> (proc.apvts, "midigated", gateButton);

    position = std::unique_ptr<Knob> (&addKnob ("position", "POSITION",
                                                juce::Slider::RotaryHorizontalVerticalDrag, " %"));
    length   = std::unique_ptr<Knob> (&addKnob ("length", "LENGTH",
                                                juce::Slider::LinearHorizontal, " s"));
    pitch    = std::unique_ptr<Knob> (&addKnob ("pitch", "PITCH",
                                                juce::Slider::LinearHorizontal, " st"));
    jitter   = std::unique_ptr<Knob> (&addKnob ("jitter", "JITTER",
                                                juce::Slider::RotaryHorizontalVerticalDrag, " %"));
    rootNote = std::unique_ptr<Knob> (&addKnob ("rootnote", "ROOT NOTE",
                                                juce::Slider::LinearHorizontal, ""));

    const std::vector<std::pair<juce::String, juce::String>> voiceRow {
        { "align",      "ALIGN"     },
        { "cutoff",     "CUTOFF"    },
        { "resonance",  "RESONANCE" },
        { "filterenv",  "FLT ENV"   },
        { "keytrack",   "KEY TRK"   },
        { "reverbsize", "SIZE"      },
        { "reverbmix",  "SPACE"     },
        { "width",      "WIDTH"     },
    };

    for (const auto& v : voiceRow)
        envKnobs.emplace_back (&addKnob (v.first, v.second,
                                         juce::Slider::RotaryHorizontalVerticalDrag, ""));

    const std::vector<std::pair<juce::String, juce::String>> envelope {
        { "attack",  "ATTACK"  },
        { "decay",   "DECAY"   },
        { "sustain", "SUSTAIN" },
        { "release", "RELEASE" },
    };

    for (const auto& e : envelope)
        envKnobs.emplace_back (&addKnob (e.first, e.second,
                                         juce::Slider::RotaryHorizontalVerticalDrag, ""));

    const std::vector<std::pair<juce::String, juce::String>> macros {
        { "density",  "DENSITY"   },
        { "size",     "SIZE"      },
        { "pitchvar", "PITCH VAR" },
        { "scatter",  "SCATTER"   },
        { "shape",    "SHAPE"     },
        { "feedback", "FEEDBACK"  },
        { "stretch",  "STRETCH"   },
        { "mix",      "MIX"       },
        { "drift",    "DRIFT"     },
        { "germinate","GERMINATE" },
        { "harmony",  "HARMONY"   },
        { "glide",    "GLIDE"     },
        { "output",   "OUTPUT"    },
    };

    for (const auto& m : macros)
        macroKnobs.emplace_back (&addKnob (m.first, m.second,
                                           juce::Slider::RotaryHorizontalVerticalDrag, ""));

    startTimerHz (10);   // keeps SLEEP's latch in sync with host automation

    setResizable (true, true);
    setResizeLimits (1000, 600, 2400, 1500);
    setSize (1400, 860);
}

SporaliaEditor::~SporaliaEditor()
{
    setLookAndFeel (nullptr);
}

void SporaliaEditor::timerCallback()
{
    tools.setSleepLatched (proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f);

    if (proc.getPresetChangeCount() != lastPresetCount)
        refreshPresetName();
    else
        updatePresetEditedMark();

    const int v = proc.engine.getActiveVoiceCount();
    voiceLabel.setText (v < 0 ? "DRONE" : juce::String (v) + " VOICES",
                        juce::dontSendNotification);
}

void SporaliaEditor::toggleSleep()
{
    if (auto* p = proc.apvts.getParameter ("freeze"))
    {
        const bool now = p->getValue() > 0.5f;
        p->beginChangeGesture();
        p->setValueNotifyingHost (now ? 0.0f : 1.0f);
        p->endChangeGesture();
        tools.setSleepLatched (! now);
    }
}

SporaliaEditor::Knob& SporaliaEditor::addKnob (const juce::String& paramID,
                                               const juce::String& caption,
                                               juce::Slider::SliderStyle style,
                                               const juce::String& suffix)
{
    auto knob = std::make_unique<Knob>();
    knob->slider.setSliderStyle (style);
    knob->slider.setName (caption);
    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 16);
    juce::ignoreUnused (suffix);
    knob->slider.setColour (juce::Slider::textBoxTextColourId, spore::text);

    knob->caption.setText (caption, juce::dontSendNotification);
    knob->caption.setFont (juce::Font (juce::FontOptions { 10.0f }).withExtraKerningFactor (0.3f));
    knob->caption.setColour (juce::Label::textColourId, spore::dim);
    knob->caption.setJustificationType (juce::Justification::centred);

    knob->attach = std::make_unique<SliderAttach> (proc.apvts, paramID, knob->slider);

    addAndMakeVisible (knob->slider);
    addAndMakeVisible (knob->caption);

    auto* raw = knob.release();
    return *raw;
}

void SporaliaEditor::refreshPresetName()
{
    lastPresetCount = proc.getPresetChangeCount();

    showingEdited = false;
    presetButton.setButtonText (proc.getCurrentPresetName());
    refreshFileLabel();
    strip.rebuild();
    repaint();
}

void SporaliaEditor::updatePresetEditedMark()
{
    const bool edited = proc.isCurrentSoundEdited();
    if (edited == showingEdited)
        return;

    showingEdited = edited;
    presetButton.setButtonText (proc.getCurrentPresetName() + (edited ? "  *" : ""));
}

void SporaliaEditor::stepPreset (int delta)
{
    // One list: the factory bank, then the user's own sounds. Stepping off
    // the end of either lands in the other, which is what a player who has
    // just saved three sounds expects.
    const int factory = (int) sporalia::factoryPresets().size();
    const auto mine = sporalia::userPresetNames();
    const int total = factory + mine.size();

    if (total == 0)
        return;

    const auto current = proc.getCurrentUserPreset();
    const int here = current.isNotEmpty()
                   ? factory + juce::jmax (0, mine.indexOf (current))
                   : proc.getCurrentProgram();

    const int next = ((here + delta) % total + total) % total;

    if (next < factory)
        proc.setCurrentProgram (next);
    else
        proc.loadUserPreset (mine[next - factory]);

    refreshPresetName();
}

namespace
{
    // Menu ids above anything the factory bank can reach.
    constexpr int saveItemId   = 9001;
    constexpr int deleteItemId = 9002;
    constexpr int userItemBase = 10000;
}

void SporaliaEditor::showPresetMenu()
{
    const auto& bank = sporalia::factoryPresets();
    const int current = proc.getCurrentProgram();

    juce::PopupMenu menu;
    menu.setLookAndFeel (&lnf);

    const auto mine = sporalia::userPresetNames();
    const auto currentUser = proc.getCurrentUserPreset();

    menu.addItem (saveItemId, "save this sound...");

    if (currentUser.isNotEmpty())
        menu.addItem (deleteItemId, "delete \"" + currentUser + "\"");

    menu.addSeparator();

    if (! mine.isEmpty())
    {
        juce::PopupMenu sub;

        for (int i = 0; i < mine.size(); ++i)
            sub.addItem (userItemBase + i, mine[i], true, mine[i] == currentUser);

        menu.addSubMenu ("my sounds", sub);
        menu.addSeparator();
    }

    // One submenu per category, in the order the bank defines.
    for (const auto& cat : sporalia::presetCategories())
    {
        juce::PopupMenu sub;
        bool any = false;

        for (size_t i = 0; i < bank.size(); ++i)
        {
            if (cat != bank[i].category)
                continue;

            sub.addItem ((int) i + 1, bank[i].name, true, (int) i == current);
            any = true;
        }

        if (any)
            menu.addSubMenu (cat, sub);
    }

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetComponent (&presetButton)
                            .withMinimumWidth (190),
                        [this, mine] (int result)
    {
        if (result == saveItemId)
        {
            askToSavePreset();
        }
        else if (result == deleteItemId)
        {
            askToDeletePreset (proc.getCurrentUserPreset());
        }
        else if (result >= userItemBase)
        {
            const int i = result - userItemBase;
            if (juce::isPositiveAndBelow (i, mine.size()) && proc.loadUserPreset (mine[i]))
            {
                refreshPresetName();
                strip.rebuild();
                strip.repaint();
            }
        }
        else if (result > 0)
        {
            proc.setCurrentProgram (result - 1);
            refreshPresetName();
        }
    });
}

void SporaliaEditor::askToSavePreset()
{
    dialog = std::make_unique<juce::AlertWindow> ("save this sound",
                                                  "Saved with its sample, in your own folder.",
                                                  juce::MessageBoxIconType::NoIcon);
    dialog->setLookAndFeel (&lnf);
    dialog->addTextEditor ("name", proc.getCurrentUserPreset(), "name");
    dialog->addButton ("save",   1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<SporaliaEditor> safe (this);

    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result)
    {
        if (safe == nullptr)
            return;

        const auto typed = safe->dialog != nullptr ? safe->dialog->getTextEditorContents ("name")
                                                   : juce::String();
        safe->dialog.reset();

        if (result == 1)
            safe->savePresetNamed (typed, false);
    }), false);
}

void SporaliaEditor::savePresetNamed (const juce::String& name, bool confirmedReplace)
{
    const auto clean = sporalia::sanitisePresetName (name);

    if (clean.isEmpty())
        return;

    if (! confirmedReplace && sporalia::userPresetFile (clean).existsAsFile())
    {
        juce::Component::SafePointer<SporaliaEditor> safe (this);

        juce::AlertWindow::showAsync (
            juce::MessageBoxOptions()
                .withIconType (juce::MessageBoxIconType::NoIcon)
                .withTitle ("replace it?")
                .withMessage ("\"" + clean + "\" already exists.")
                .withButton ("replace")
                .withButton ("cancel"),
            [safe, clean] (int result)
            {
                if (result == 1 && safe != nullptr)
                    safe->savePresetNamed (clean, true);
            });

        return;
    }

    if (proc.saveUserPreset (clean))
        refreshPresetName();
}

void SporaliaEditor::askToDeletePreset (const juce::String& name)
{
    if (name.isEmpty())
        return;

    juce::Component::SafePointer<SporaliaEditor> safe (this);

    juce::AlertWindow::showAsync (
        juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::NoIcon)
            .withTitle ("delete it?")
            .withMessage ("\"" + name + "\" goes to the trash. The sound stays as it is.")
            .withButton ("delete")
            .withButton ("cancel"),
        [safe, name] (int result)
        {
            if (result == 1 && safe != nullptr && safe->proc.deleteUserPreset (name))
                safe->refreshPresetName();
        });
}

void SporaliaEditor::refreshFileLabel()
{
    fileLabel.setText (proc.getLoadedFileName(), juce::dontSendNotification);

    const auto path = proc.getLoadedFilePath();
    fileLabel.setTooltip (path.isNotEmpty() ? path : juce::String ("generated texture"));
}

void SporaliaEditor::openFileChooser()
{
    if (juce::ModifierKeys::getCurrentModifiers().isPopupMenu())
    {
        proc.loadDefaultTexture();
        refreshFileLabel();
        strip.rebuild();
        strip.repaint();
        return;
    }

    chooser = std::make_unique<juce::FileChooser> ("Load a sample",
                                                   juce::File{}, "*.wav;*.aif;*.aiff;*.flac;*.mp3");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                          | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file.existsAsFile() && proc.loadSampleFile (file))
        {
            refreshFileLabel();
            strip.rebuild();
            strip.repaint();
        }
    });
}

void SporaliaEditor::paint (juce::Graphics& g)
{
    g.fillAll (spore::bg);

    g.setColour (spore::line);
    auto r = getLocalBounds();
    g.drawVerticalLine (250, 70.0f, (float) r.getBottom() - 342.0f);
    g.drawHorizontalLine (r.getBottom() - 342, 0.0f, (float) r.getWidth());
    g.drawHorizontalLine (r.getBottom() - 202, 0.0f, (float) r.getWidth());
    g.drawHorizontalLine (r.getBottom() - 90,  0.0f, (float) r.getWidth());
}

void SporaliaEditor::resized()
{
    auto r = getLocalBounds();

    auto header = r.removeFromTop (70);
    titleLabel.setBounds (header.removeFromLeft (250).reduced (20, 8));
    auto presetArea = header.removeFromLeft (juce::jmin (470, header.getWidth() / 2)).reduced (10, 18);
    prevPresetButton.setBounds (presetArea.removeFromLeft (26));
    nextPresetButton.setBounds (presetArea.removeFromRight (26));
    presetButton.setBounds (presetArea.reduced (8, 0));
    auto bottom = r.removeFromBottom (90);
    footerLabel.setBounds (bottom.removeFromRight (230).reduced (14, 22));
    strip.setBounds (bottom.reduced (24, 14));

    auto envRow   = r.removeFromBottom (112);
    auto macroRow = r.removeFromBottom (140);
    auto body     = r;

    auto left = body.removeFromLeft (250).reduced (20, 10);
    subtitleLabel.setBounds (left.removeFromTop (46));
    left.removeFromTop (10);
    fileLabel.setBounds (left.removeFromTop (18));
    loadButton.setBounds (left.removeFromTop (24).withWidth (120));
    left.removeFromTop (18);

    auto place = [&left] (Knob& k, int h)
    {
        k.caption.setBounds (left.removeFromTop (13));
        k.slider.setBounds  (left.removeFromTop (h));
        left.removeFromTop (10);
    };

    if (position) place (*position, 70);
    if (length)   place (*length,   30);
    if (pitch)    place (*pitch,    30);
    if (jitter)   place (*jitter,   58);

    // Keep both buttons anchored to the bottom of the column so they can't be
    // squeezed off by the knobs above them.
    gateButton.setBounds    (left.removeFromBottom (24).withWidth (110));
    left.removeFromBottom (6);
    reverseButton.setBounds (left.removeFromBottom (24).withWidth (110));

    tools.setBounds (body.removeFromRight (185));
    field.setBounds (body.reduced (10));

    auto layOutRow = [] (juce::Rectangle<int> row,
                         std::vector<std::unique_ptr<Knob>>& knobs)
    {
        const int n = (int) knobs.size();
        const int w = juce::jmax (56, row.getWidth() / juce::jmax (1, n));
        for (auto& k : knobs)
        {
            auto cell = row.removeFromLeft (w).reduced (6, 8);
            k->caption.setBounds (cell.removeFromTop (14));
            k->slider.setBounds  (cell);
        }
    };

    layOutRow (macroRow, macroKnobs);

    voiceLabel.setBounds (envRow.removeFromRight (150).reduced (14, 36));

    auto rootCell = envRow.removeFromRight (190).reduced (10, 22);
    if (rootNote)
    {
        rootNote->caption.setBounds (rootCell.removeFromTop (14));
        rootNote->slider.setBounds  (rootCell.removeFromTop (34));
    }

    layOutRow (envRow, envKnobs);
}
