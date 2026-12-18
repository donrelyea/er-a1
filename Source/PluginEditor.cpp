#include "PluginEditor.h"

#include "ParamIDs.h"
#include "Synth/Presets.h"
#include "WindowPlacement.h"

#include <cmath>

namespace {

juce::Font uiFont (float size, bool bold = false)
{
    auto options = juce::FontOptions (size);
    if (bold)
        options = options.withStyle ("Bold");
    return juce::Font (options);
}

juce::String noteName (int note)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    note = juce::jlimit (0, 127, note);
    return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
}

const juce::Colour kPanel { 0xffc3ced6 };
const juce::Colour kInset { 0xffd7e0e6 };
const juce::Colour kInk { 0xff1e272e };
const juce::Colour kMuted { 0xff3e4b54 };
const juce::Colour kAmber { 0xffffb15a };
const juce::Colour kLed { 0xffff3a22 };
const juce::Colour kRubber { 0xff2d343b };

} // namespace

struct EraEditor::Knob
{
    juce::Label label;
    juce::Slider slider;
    const char* leaf = nullptr;
    bool perPart = true;
};

struct EraEditor::Laf : juce::LookAndFeel_V4
{
    Laf()
    {
        setColour (juce::Slider::textBoxTextColourId, kInk);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::rotarySliderFillColourId, kAmber.darker (0.15f));
        setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff8ea0aa));
        setColour (juce::Label::textColourId, kInk);
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xffeef3f6));
        setColour (juce::ComboBox::textColourId, kInk);
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff7f8e98));
        setColour (juce::ComboBox::arrowColourId, kMuted);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xffeef3f6));
        setColour (juce::PopupMenu::textColourId, kInk);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, kAmber);
        setColour (juce::TextButton::buttonColourId, kRubber);
        setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe7eef2));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        const float radius = juce::jmin (width, height) * 0.38f;
        const float cx = x + width * 0.5f;
        const float cy = y + height * 0.42f;
        juce::Rectangle<float> dial (cx - radius, cy - radius, radius * 2.f, radius * 2.f);
        g.setColour (juce::Colour (0xffc9d3da));
        g.fillEllipse (dial.expanded (3.f));
        g.setColour (juce::Colour (0xff2a3138));
        g.fillEllipse (dial);
        g.setColour (juce::Colour (0xff4a545c));
        g.drawEllipse (dial, 1.4f);
        const float angle = startAngle + position * (endAngle - startAngle);
        juce::Path pointer;
        pointer.addRectangle (-1.3f, -radius + 3.f, 2.6f, radius * 0.55f);
        g.setColour (juce::Colour (0xfff4f7f8));
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
        juce::Path arc;
        arc.addCentredArc (cx, cy, radius + 5.f, radius + 5.f, 0.f, startAngle, angle, true);
        g.setColour (kAmber.darker (0.05f));
        g.strokePath (arc, juce::PathStrokeType (2.2f));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& background, bool highlighted, bool down) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto colour = background;
        if (down)
            colour = colour.brighter (0.12f);
        else if (highlighted)
            colour = colour.brighter (0.06f);
        g.setColour (colour);
        g.fillRoundedRectangle (bounds, 4.f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (bounds, 4.f, 1.f);
    }
};

struct EraEditor::StepKeys : public juce::Component
{
    std::function<void (int, int)> onStep;
    std::function<void (int, bool)> onKey;
    bool triggers[16] {};
    bool held[16] {};
    int selected = 0;
    int playhead = -1;
    bool keys = false;
    int root = 36;

    int indexAt (juce::Point<float> p) const
    {
        const float w = getWidth() / 16.f;
        const int i = (int) (p.x / w);
        return (i >= 0 && i < 16) ? i : -1;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i < 0)
            return;
        if (keys)
        {
            held[i] = true;
            if (onKey)
                onKey (i, true);
            repaint();
            return;
        }
        if (onStep)
            onStep (i, e.getNumberOfClicks());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! keys)
            return;
        for (int i = 0; i < 16; ++i)
        {
            if (! held[i])
                continue;
            held[i] = false;
            if (onKey)
                onKey (i, false);
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float w = getWidth() / 16.f;
        g.setFont (uiFont (11.f, true));
        for (int i = 0; i < 16; ++i)
        {
            auto key = juce::Rectangle<float> (i * w + 3.f, 16.f, w - 6.f, (float) getHeight() - 20.f);
            const bool on = keys ? held[i] : triggers[i];
            g.setColour (on && keys ? juce::Colour (0xff6d7880) : juce::Colour (0xff3c454c));
            g.fillRoundedRectangle (key, 4.f);
            g.setColour (juce::Colour (0xff1c242a).withAlpha (0.45f));
            g.drawRoundedRectangle (key, 4.f, 1.f);
            if (! keys && i == selected)
            {
                g.setColour (kAmber);
                g.drawRoundedRectangle (key.expanded (1.f), 5.f, 2.f);
            }
            auto led = juce::Rectangle<float> (key.getCentreX() - 5.f, 2.f, 10.f, 10.f);
            const bool head = playhead == i;
            const bool lit = keys ? held[i] : triggers[i];
            g.setColour (head ? juce::Colour (0xffffe7a3) : (lit ? kLed : juce::Colour (0xff5c403c)));
            g.fillEllipse (led);
            g.setColour (juce::Colour (0xffe7eef2));
            const juce::String caption = keys ? noteName (root + i) : juce::String (pageNumber (i));
            g.drawText (caption, key.reduced (1.f, 8.f), juce::Justification::centredBottom, false);
        }
    }

    static int pageNumber (int i) { return i + 1; }
};

struct EraEditor::DragButton : public juce::TextButton
{
    std::function<juce::File()> provider;
    void mouseDown (const juce::MouseEvent& e) override
    {
        armed = false;
        TextButton::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (armed || e.getDistanceFromDragStart() < 8.f || provider == nullptr)
            return;
        armed = true;
        const auto file = provider();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
    bool armed = false;
};

EraEditor::EraEditor (EraAudioProcessor& processor)
    : juce::AudioProcessorEditor (&processor), proc (processor), laf (std::make_unique<Laf>())
{
    setLookAndFeel (laf.get());
    setWantsKeyboardFocus (true);
    build();
    setSize (designWidth, designHeight);
    era::EditorSizeLimits limits { minWidth, minHeight, designMaxWidth, designMaxHeight };
    era::fitEditorSizeToDisplays (*this, limits);
    minWidth = limits.minW;
    minHeight = limits.minH;
    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, designMaxWidth, designMaxHeight);
    startTimerHz (30);
}

EraEditor::~EraEditor()
{
    ++screenPlacementGeneration;
    setLookAndFeel (nullptr);
}

void EraEditor::parentHierarchyChanged()
{
    if (isShowing())
        scheduleScreenPlacement();
}

void EraEditor::visibilityChanged()
{
    if (! isShowing())
    {
        ++screenPlacementGeneration;
        screenPlacementPending = false;
        return;
    }
    scheduleScreenPlacement();
}

void EraEditor::scheduleScreenPlacement()
{
    // Hosts restore the saved window frame when the editor is attached or shown,
    // sometimes a moment after this component becomes visible. A short burst of
    // one-shot checks runs after that restore and then stops, so a later drag or
    // resize is left alone. SafePointer drops the callback if the editor closes.
    if (applyingScreenPlacement || screenPlacementPending || ! isShowing())
        return;

    screenPlacementPending = true;
    const int generation = ++screenPlacementGeneration;
    juce::Component::SafePointer<EraEditor> safe (this);
    // The last check is only there to catch a host that writes the saved frame
    // again in response to the size change on an earlier check.
    for (const int delayMs : { 0, 150, 500, 1000 })
    {
        const bool lastAttempt = delayMs == 1000;
        juce::Timer::callAfterDelay (delayMs, [safe, generation, lastAttempt] {
            if (safe != nullptr)
                safe->applyScreenPlacement (generation, lastAttempt);
        });
    }
}

void EraEditor::applyScreenPlacement (int generation, bool lastAttempt)
{
    if (generation != screenPlacementGeneration)
        return;
    if (lastAttempt)
        screenPlacementPending = false;
    if (applyingScreenPlacement || ! isShowing())
        return;

    const juce::ScopedValueSetter<bool> guard (applyingScreenPlacement, true);
    era::EditorSizeLimits limits { minWidth, minHeight, designMaxWidth, designMaxHeight };
    era::recoverEditorWindow (*this, limits);
    minWidth = limits.minW;
    minHeight = limits.minH;
}

void EraEditor::styleKnob (juce::Slider& slider) const
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 16);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.18f,
                                juce::MathConstants<float>::pi * 2.82f, true);
    slider.setMouseDragSensitivity (170);
}

void EraEditor::build()
{
    auto addKnob = [this] (const char* leaf, const char* text, bool perPart) {
        auto knob = std::make_unique<Knob>();
        knob->leaf = leaf;
        knob->perPart = perPart;
        knob->label.setText (text, juce::dontSendNotification);
        knob->label.setFont (uiFont (11.f, true));
        knob->label.setJustificationType (juce::Justification::centred);
        knob->label.setColour (juce::Label::textColourId, kMuted);
        styleKnob (knob->slider);
        addAndMakeVisible (knob->label);
        addAndMakeVisible (knob->slider);
        knobs.push_back (std::move (knob));
    };

    addKnob (eraid::portamento, "PORTA", true);
    addKnob (eraid::balance, "BALANCE", true);
    addKnob (eraid::osc2, "OSC2", true);
    addKnob (eraid::wave1, "OSC1", true);
    addKnob (eraid::wave2, "OSC2 WAV", true);
    addKnob (eraid::oscmod, "OSC MOD", true);
    addKnob (eraid::cutoff, "CUTOFF", true);
    addKnob (eraid::resonance, "RESO", true);
    addKnob (eraid::eg, "EG INT", true);
    addKnob (eraid::decay, "DECAY", true);
    addKnob (eraid::level, "LEVEL", true);
    addKnob (eraid::vel, "VEL", true);
    addKnob (eraid::pan, "PAN", true);
    addKnob (eraid::modtype, "MOD", true);
    addKnob (eraid::moddest, "DEST", true);
    addKnob (eraid::modspeed, "SPEED", true);
    addKnob (eraid::moddepth, "DEPTH", true);
    addKnob (eraid::fxtype, "EFFECT", true);
    addKnob (eraid::fxdepth, "FX DEPTH", true);
    addKnob (eraid::fxtime, "FX TIME", true);
    addKnob (eraid::motion, "MOTION", true);
    addKnob (eraid::motiontarget, "TARGET", true);
    addKnob (eraid::master, "MASTER", false);
    addKnob (eraid::tempo, "TEMPO", false);
    addKnob (eraid::swing, "SWING", false);
    addKnob (eraid::length, "LENGTH", false);
    addKnob (eraid::bend, "BEND", false);

    title.setText ("ER-A1", juce::dontSendNotification);
    title.setFont (uiFont (32.f, true));
    title.setColour (juce::Label::textColourId, kInk);
    subtitle.setText ("TWO-PART ANALOG MODELING", juce::dontSendNotification);
    subtitle.setFont (uiFont (11.f, true));
    subtitle.setColour (juce::Label::textColourId, kMuted);
    status.setFont (uiFont (12.5f));
    status.setColour (juce::Label::textColourId, kMuted);
    status.setText ("MIDI mode. Both parts play incoming notes. Drag a pattern onto a Reason lane when you want the steps there.",
                    juce::dontSendNotification);
    origLabel.setText ("ORIG", juce::dontSendNotification);
    origLabel.setFont (uiFont (11.f, true));
    origLabel.setJustificationType (juce::Justification::centred);
    octaveLabel.setJustificationType (juce::Justification::centred);
    octaveLabel.setFont (uiFont (12.f, true));
    noteLabel.setText ("NOTE", juce::dontSendNotification);
    gateLabel.setText ("GATE", juce::dontSendNotification);
    noteReadout.setFont (uiFont (14.f, true));
    for (auto* label : { &title, &subtitle, &status, &origLabel, &octaveLabel, &noteLabel, &gateLabel, &noteReadout })
    {
        label->setColour (juce::Label::textColourId, label == &title ? kInk : kMuted);
        addAndMakeVisible (*label);
    }
    noteReadout.setColour (juce::Label::textColourId, kInk);

    for (int i = 0; i < era::patchCount(); ++i)
        presetBox.addItem (era::patchAt (i).name, i + 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this] {
        if (! refreshing && presetBox.getSelectedId() > 0)
            proc.setCurrentProgram (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    layerBox.addItem ("All", 1);
    for (int ch = 1; ch <= 16; ++ch)
        layerBox.addItem ("Ch " + juce::String (ch), ch + 1);
    addAndMakeVisible (layerBox);
    layerAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, eraid::layerch, layerBox);

    partButtons[0].setButtonText ("PART 1");
    partButtons[1].setButtonText ("PART 2");
    partButtons[0].onClick = [this] { setVisiblePart (0); };
    partButtons[1].onClick = [this] { setVisiblePart (1); };
    for (int i = 0; i < 4; ++i)
    {
        pageButtons[i].setButtonText (juce::String (i + 1));
        pageButtons[i].onClick = [this, i] {
            page = i;
            refreshStepEditor();
            repaint();
        };
        addAndMakeVisible (pageButtons[i]);
    }
    for (auto* b : { &partButtons[0], &partButtons[1], &modeMidi, &modeSeq, &modeBoth, &routeLayer, &routeSplit,
                     &playButton, &keysButton, &octDown, &octUp, &distButton, &syncButton, &accentButton, &glideButton, &saveButton })
        addAndMakeVisible (*b);

    modeMidi.onClick = [this] { setChoice (eraid::playmode, 0); };
    modeSeq.onClick = [this] { setChoice (eraid::playmode, 1); };
    modeBoth.onClick = [this] { setChoice (eraid::playmode, 2); };
    routeLayer.onClick = [this] { setChoice (eraid::route, 0); };
    routeSplit.onClick = [this] { setChoice (eraid::route, 1); };
    playButton.setClickingTogglesState (true);
    runAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, eraid::run, playButton);
    keysButton.setClickingTogglesState (true);
    keysButton.onClick = [this] {
        keysMode = keysButton.getToggleState();
        if (steps)
        {
            steps->keys = keysMode;
            steps->repaint();
        }
    };
    octDown.onClick = [this] { octave = juce::jlimit (0, 7, octave - 1); refreshStepEditor(); };
    octUp.onClick = [this] { octave = juce::jlimit (0, 7, octave + 1); refreshStepEditor(); };
    accentButton.setClickingTogglesState (true);
    glideButton.setClickingTogglesState (true);
    distButton.setClickingTogglesState (true);
    syncButton.setClickingTogglesState (true);
    accentButton.onClick = [this] { if (! refreshing) writeSelectedStep(); };
    glideButton.onClick = [this] { if (! refreshing) writeSelectedStep(); };

    noteSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    noteSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    noteSlider.setRange (24, 96, 1);
    noteSlider.setDoubleClickReturnValue (true, 60);
    gateSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gateSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 18);
    gateSlider.setRange (0.08, 4.0, 0.01);
    gateSlider.setDoubleClickReturnValue (true, 0.8);
    noteSlider.onValueChange = [this] {
        noteReadout.setText (noteName ((int) noteSlider.getValue()), juce::dontSendNotification);
        if (! refreshing)
            writeSelectedStep();
    };
    gateSlider.onValueChange = [this] { if (! refreshing) writeSelectedStep(); };
    addAndMakeVisible (noteSlider);
    addAndMakeVisible (gateSlider);

    steps = std::make_unique<StepKeys>();
    steps->onStep = [this] (int index, int clicks) {
        selected = index;
        const int abs = selectedIndex();
        if (clicks >= 2)
        {
            era::Step cleared;
            cleared.on = false;
            cleared.pitch = 60;
            cleared.gate = 0.8f;
            proc.setStep (part, abs, cleared);
        }
        else
        {
            auto step = proc.getStep (part, abs);
            step.on = ! step.on;
            proc.setStep (part, abs, step);
        }
        refreshStepEditor();
    };
    steps->onKey = [this] (int index, bool down) {
        const int note = (octave + 1) * 12 + index;
        proc.previewNote (part, juce::jlimit (0, 127, note), down);
    };
    addAndMakeVisible (*steps);

    auto makeDrag = [this] (const juce::String& text, int which) {
        auto drag = std::make_unique<DragButton>();
        drag->setButtonText (text);
        drag->provider = [this, which] { return makeDragFile (which); };
        addAndMakeVisible (*drag);
        return drag;
    };
    drag1 = makeDrag ("Drag Part 1", 0);
    drag2 = makeDrag ("Drag Part 2", 1);
    dragBoth = makeDrag ("Drag Both", 2);
    saveButton.onClick = [this] {
        auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ER-A1");
        start.createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Save ER-A1 MIDI", start.getChildFile ("ER-A1.mid"), "*.mid");
        const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                           | juce::FileBrowserComponent::canSelectFiles;
        chooser->launchAsync (flags, [this] (const juce::FileChooser& dialog) {
            auto dest = dialog.getResult();
            if (dest == juce::File())
                return;
            if (! dest.hasFileExtension ("mid"))
                dest = dest.withFileExtension ("mid");
            proc.writeMidiFile (2, dest);
            status.setText ("Saved " + dest.getFullPathName(), juce::dontSendNotification);
        });
    };

    for (auto& knob : knobs)
        if (! knob->perPart)
        {
            globalSliders.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                proc.apvts, knob->leaf, knob->slider));
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (knob->leaf)))
            {
                knob->slider.textFromValueFunction = [p] (double value) {
                    return p->getText (p->convertTo0to1 ((float) value), 8);
                };
                knob->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
                knob->slider.updateText();
            }
        }

    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    bindPart();
    refreshStepEditor();
    refreshChrome();
}

void EraEditor::bindPart()
{
    partSliders.clear();
    partButtonsAttach.clear();
    refreshing = true;
    for (auto& knob : knobs)
    {
        if (! knob->perPart)
            continue;
        const auto id = juce::String (eraid::pid (part, knob->leaf));
        partSliders.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, knob->slider));
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
        {
            knob->slider.textFromValueFunction = [p] (double value) {
                return p->getText (p->convertTo0to1 ((float) value), 10);
            };
            knob->slider.valueFromTextFunction = [p] (const juce::String& text) {
                return (double) p->convertFrom0to1 (p->getValueForText (text));
            };
            knob->slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            knob->slider.updateText();
        }
    }
    partButtonsAttach.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, eraid::pid (part, eraid::distort), distButton));
    partButtonsAttach.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, eraid::pid (part, eraid::modsync), syncButton));
    refreshing = false;
}

void EraEditor::setVisiblePart (int next)
{
    part = juce::jlimit (0, 1, next);
    bindPart();
    refreshStepEditor();
    refreshChrome();
    repaint();
}

void EraEditor::setChoice (const char* id, int index)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
}

int EraEditor::choice (const char* id) const
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
        return (int) std::lround (p->convertFrom0to1 (p->getValue()));
    return 0;
}

int EraEditor::selectedIndex() const
{
    return juce::jlimit (0, era::kMaxSteps - 1, page * 16 + selected);
}

void EraEditor::writeSelectedStep()
{
    auto step = proc.getStep (part, selectedIndex());
    step.pitch = (int) noteSlider.getValue();
    step.gate = (float) gateSlider.getValue();
    step.accent = accentButton.getToggleState();
    step.glide = glideButton.getToggleState();
    proc.setStep (part, selectedIndex(), step);
}

void EraEditor::refreshStepEditor()
{
    refreshing = true;
    const auto step = proc.getStep (part, selectedIndex());
    if (! noteSlider.isMouseButtonDown())
        noteSlider.setValue (step.pitch, juce::dontSendNotification);
    if (! gateSlider.isMouseButtonDown())
        gateSlider.setValue (step.gate, juce::dontSendNotification);
    if (! accentButton.isMouseButtonDown())
        accentButton.setToggleState (step.accent, juce::dontSendNotification);
    if (! glideButton.isMouseButtonDown())
        glideButton.setToggleState (step.glide, juce::dontSendNotification);
    noteReadout.setText (noteName ((int) noteSlider.getValue()), juce::dontSendNotification);
    octaveLabel.setText ("C" + juce::String (octave), juce::dontSendNotification);
    if (steps)
    {
        steps->keys = keysMode;
        steps->selected = selected;
        steps->root = (octave + 1) * 12;
        const int head = proc.getPlayhead();
        steps->playhead = (head >= page * 16 && head < page * 16 + 16) ? head - page * 16 : -1;
        for (int i = 0; i < 16; ++i)
            steps->triggers[i] = proc.getStep (part, page * 16 + i).on;
        steps->repaint();
    }
    refreshing = false;
}

juce::File EraEditor::makeDragFile (int which)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ER-A1");
    dir.createDirectory();
    const auto cutoff = juce::Time::getCurrentTime() - juce::RelativeTime::hours (2);
    for (const auto& old : dir.findChildFiles (juce::File::findFiles, false, "*.mid"))
        if (old.getLastModificationTime() < cutoff)
            old.deleteFile();
    const char* tag = which == 0 ? "Part1" : (which == 1 ? "Part2" : "Both");
    auto file = dir.getChildFile ("ERA1_" + juce::String (tag) + "_" + juce::Uuid().toString().substring (0, 8) + ".mid");
    proc.writeMidiFile (which, file);
    status.setText ("Dragging " + file.getFileName() + "  —  drop it on a Reason instrument lane.", juce::dontSendNotification);
    return file;
}

void EraEditor::paint (juce::Graphics& g)
{
    g.fillAll (kPanel);
    g.setColour (juce::Colour (0xffb4c1ca));
    g.fillRect (getLocalBounds().reduced (8));

    auto screw = [&] (float x, float y) {
        g.setColour (juce::Colour (0xff8b99a2));
        g.fillEllipse (x, y, 13.f, 13.f);
        g.setColour (juce::Colour (0xff55636c));
        g.drawLine (x + 2.f, y + 6.5f, x + 11.f, y + 6.5f, 1.2f);
    };
    screw (14.f, 14.f);
    screw ((float) getWidth() - 28.f, 14.f);
    screw (14.f, (float) getHeight() - 28.f);
    screw ((float) getWidth() - 28.f, (float) getHeight() - 28.f);

    auto frame = [&] (juce::Rectangle<int> area, const juce::String& name) {
        if (area.isEmpty())
            return;
        g.setColour (kInset);
        g.fillRoundedRectangle (area.toFloat(), 8.f);
        g.setColour (juce::Colour (0xff80909a));
        g.drawRoundedRectangle (area.toFloat(), 8.f, 1.2f);
        g.setColour (kMuted);
        g.setFont (uiFont (11.f, true));
        g.drawText (name, area.getX() + 10, area.getY() + 3, area.getWidth() - 16, 14, juce::Justification::centredLeft);
    };
    frame (oscArea, "OSCILLATOR");
    frame (filterArea, "FILTER");
    frame (ampArea, "AMP");
    frame (modArea, "MOD");
    frame (fxArea, "EFFECT");
    frame (seqArea, "PATTERN");

    const bool orig = proc.atOriginalValue();
    auto led = origLabel.getBounds().toFloat().reduced (2.f);
    g.setColour (orig ? kAmber : juce::Colour (0xff8d9aa3));
    g.fillRoundedRectangle (led, 4.f);
}

void EraEditor::resized()
{
    auto area = getLocalBounds().reduced (18);
    auto header = area.removeFromTop (58);
    auto titleCol = header.removeFromLeft (228);
    title.setBounds (titleCol.removeFromTop (36).reduced (0, 0));
    subtitle.setBounds (titleCol.reduced (2, 0));
    subtitle.setFont (uiFont (10.f, true));
    auto preset = header.removeFromLeft (220).reduced (6, 12);
    presetBox.setBounds (preset);
    modeMidi.setBounds (header.removeFromLeft (64).reduced (3, 14));
    modeSeq.setBounds (header.removeFromLeft (58).reduced (3, 14));
    modeBoth.setBounds (header.removeFromLeft (64).reduced (3, 14));
    routeLayer.setBounds (header.removeFromLeft (70).reduced (3, 14));
    routeSplit.setBounds (header.removeFromLeft (64).reduced (3, 14));
    layerBox.setBounds (header.removeFromLeft (88).reduced (4, 14));
    playButton.setBounds (header.removeFromRight (78).reduced (4, 14));

    auto partRow = area.removeFromTop (78);
    partButtons[0].setBounds (partRow.removeFromLeft (92).reduced (4, 24));
    partButtons[1].setBounds (partRow.removeFromLeft (92).reduced (4, 24));
    origLabel.setBounds (partRow.removeFromLeft (58).reduced (6, 26));
    auto globals = partRow;
    const int gw = juce::jmax (70, globals.getWidth() / 5);
    for (int i = 22; i <= 26 && i < (int) knobs.size(); ++i)
    {
        auto cell = globals.removeFromLeft (gw).reduced (2, 0);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (14));
        knobs[(size_t) i]->slider.setBounds (cell);
    }

    auto top = area.removeFromTop (196);
    oscArea = top.removeFromLeft ((int) (top.getWidth() * 0.52f)).reduced (4);
    auto right = top;
    filterArea = right.removeFromTop (right.getHeight() / 2).reduced (4);
    ampArea = right.reduced (4);

    auto place = [] (juce::Rectangle<int> zone, std::vector<std::unique_ptr<Knob>>& items, int first, int count, juce::Component* extra) {
        auto inner = zone.reduced (8, 18);
        const int cells = count + (extra != nullptr ? 1 : 0);
        const int w = juce::jmax (48, inner.getWidth() / juce::jmax (1, cells));
        for (int i = 0; i < count; ++i)
        {
            auto cell = inner.removeFromLeft (w).reduced (2, 0);
            items[(size_t) (first + i)]->label.setBounds (cell.removeFromTop (14));
            items[(size_t) (first + i)]->slider.setBounds (cell);
        }
        if (extra != nullptr)
        {
            auto button = inner.reduced (8, 22);
            button = button.withSizeKeepingCentre (juce::jmin (84, button.getWidth()), juce::jmin (32, button.getHeight()));
            extra->setBounds (button);
        }
    };
    place (oscArea, knobs, 0, 6, nullptr);
    place (filterArea, knobs, 6, 4, nullptr);
    place (ampArea, knobs, 10, 3, &distButton);

    auto mid = area.removeFromTop (168);
    modArea = mid.removeFromLeft ((int) (mid.getWidth() * 0.56f)).reduced (4);
    fxArea = mid.reduced (4);
    place (modArea, knobs, 13, 4, &syncButton);
    place (fxArea, knobs, 17, 3, nullptr);

    seqArea = area.reduced (4);
    auto seqInner = seqArea.reduced (10, 20);
    auto pages = seqInner.removeFromTop (28);
    for (int i = 0; i < 4; ++i)
        pageButtons[i].setBounds (pages.removeFromLeft (36).reduced (2, 2));
    keysButton.setBounds (pages.removeFromLeft (64).reduced (6, 2));
    octDown.setBounds (pages.removeFromLeft (28).reduced (2, 2));
    octaveLabel.setBounds (pages.removeFromLeft (42).reduced (0, 4));
    octUp.setBounds (pages.removeFromLeft (28).reduced (2, 2));
    auto motionCell = pages.removeFromRight (juce::jmin (280, pages.getWidth() / 2));
    auto targetCell = motionCell.removeFromRight (motionCell.getWidth() / 2);
    knobs[20]->label.setBounds (motionCell.removeFromTop (12));
    knobs[20]->slider.setBounds (motionCell);
    knobs[21]->label.setBounds (targetCell.removeFromTop (12));
    knobs[21]->slider.setBounds (targetCell);

    if (steps)
        steps->setBounds (seqInner.removeFromTop (juce::jmax (88, seqInner.getHeight() - 78)));
    auto edit = seqInner.removeFromTop (36);
    noteLabel.setBounds (edit.removeFromLeft (42));
    noteReadout.setBounds (edit.removeFromLeft (48));
    noteSlider.setBounds (edit.removeFromLeft (juce::jmin (220, edit.getWidth() / 3)));
    gateLabel.setBounds (edit.removeFromLeft (40));
    gateSlider.setBounds (edit.removeFromLeft (juce::jmin (180, edit.getWidth() / 2)));
    accentButton.setBounds (edit.removeFromLeft (74).reduced (3, 4));
    glideButton.setBounds (edit.removeFromLeft (70).reduced (3, 4));
    auto drag = seqInner.removeFromTop (32);
    if (drag1)
        drag1->setBounds (drag.removeFromLeft (120).reduced (3, 2));
    if (drag2)
        drag2->setBounds (drag.removeFromLeft (120).reduced (3, 2));
    if (dragBoth)
        dragBoth->setBounds (drag.removeFromLeft (120).reduced (3, 2));
    saveButton.setBounds (drag.removeFromLeft (100).reduced (3, 2));
    status.setBounds (seqInner.removeFromTop (20));
}

void EraEditor::refreshChrome()
{
    auto paintMode = [] (juce::TextButton& button, bool on) {
        const auto bg = on ? kAmber : kRubber;
        const auto fg = on ? juce::Colour (0xff2a2116) : juce::Colour (0xffe7eef2);
        button.setColour (juce::TextButton::buttonColourId, bg);
        button.setColour (juce::TextButton::buttonOnColourId, bg);
        button.setColour (juce::TextButton::textColourOffId, fg);
        button.setColour (juce::TextButton::textColourOnId, fg);
    };
    const int mode = choice (eraid::playmode);
    paintMode (modeMidi, mode == 0);
    paintMode (modeSeq, mode == 1);
    paintMode (modeBoth, mode == 2);
    const int route = choice (eraid::route);
    paintMode (routeLayer, route == 0);
    paintMode (routeSplit, route == 1);
    paintMode (partButtons[0], part == 0);
    paintMode (partButtons[1], part == 1);
    const int bars = choice (eraid::length);
    for (int i = 0; i < 4; ++i)
        paintMode (pageButtons[i], page == i && i < bars);
    playButton.setButtonText (playButton.getToggleState() ? "Stop" : "Play");
    paintMode (playButton, playButton.getToggleState() || proc.isHostPlaying());
    paintMode (distButton, distButton.getToggleState());
    paintMode (syncButton, syncButton.getToggleState());
    paintMode (accentButton, accentButton.getToggleState());
    paintMode (glideButton, glideButton.getToggleState());
    paintMode (keysButton, keysMode);
}

void EraEditor::timerCallback()
{
    refreshChrome();

    if (! presetBox.isPopupActive() && presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);

    const bool editing = noteSlider.isMouseButtonDown() || gateSlider.isMouseButtonDown()
                         || accentButton.isMouseButtonDown() || glideButton.isMouseButtonDown();
    if (! editing)
        refreshStepEditor();
    else if (steps)
    {
        const int head = proc.getPlayhead();
        steps->playhead = (head >= page * 16 && head < page * 16 + 16) ? head - page * 16 : -1;
        steps->repaint();
    }

    const int modeNow = choice (eraid::playmode);
    const int routeNow = choice (eraid::route);
    juce::String line = modeNow == 0 ? "MIDI" : (modeNow == 1 ? "Sequencer" : "MIDI + sequencer");
    line += routeNow == 0 ? "  ·  layer" : "  ·  split ch 1 / ch 2";
    if (proc.isHostPlaying())
        line += "  ·  host " + juce::String (proc.getLiveTempo(), 1) + " bpm";
    else if (playButton.getToggleState() && modeNow != 0)
        line += "  ·  internal " + juce::String (proc.getLiveTempo(), 1) + " bpm";
    if (! status.getText().startsWith ("Dragging") && ! status.getText().startsWith ("Saved"))
        status.setText (line, juce::dontSendNotification);
    repaint();
}

bool EraEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        if (auto* p = proc.apvts.getParameter (eraid::run))
            p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.f : 1.f);
        return true;
    }
    return false;
}

juce::AudioProcessorEditor* EraAudioProcessor::createEditor()
{
    return new EraEditor (*this);
}
