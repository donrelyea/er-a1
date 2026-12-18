#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

class EraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EraEditor (EraAudioProcessor&);
    ~EraEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void setVisiblePart (int part);

private:
    struct Laf;
    struct Knob;
    struct StepKeys;
    struct DragButton;

    void timerCallback() override;
    void scheduleScreenPlacement();
    void applyScreenPlacement (int generation, bool lastAttempt);
    void build();
    void refreshChrome();
    void bindPart();
    void styleKnob (juce::Slider& slider) const;
    void setChoice (const char* id, int index);
    int choice (const char* id) const;
    void refreshStepEditor();
    void writeSelectedStep();
    juce::File makeDragFile (int which);
    int selectedIndex() const;

    static constexpr int designWidth = 1200;
    static constexpr int designHeight = 820;
    static constexpr int designMinWidth = 980;
    static constexpr int designMinHeight = 680;
    static constexpr int designMaxWidth = 2000;
    static constexpr int designMaxHeight = 1360;

    EraAudioProcessor& proc;
    std::unique_ptr<Laf> laf;
    int minWidth = designMinWidth;
    int minHeight = designMinHeight;
    int screenPlacementGeneration = 0;
    bool screenPlacementPending = false;
    bool applyingScreenPlacement = false;
    int part = 0;
    int page = 0;
    int selected = 0;
    int octave = 2;
    bool keysMode = false;
    bool refreshing = false;

    juce::Label title, subtitle, status, origLabel, octaveLabel;
    juce::ComboBox presetBox, layerBox;
    juce::TextButton modeMidi { "MIDI" }, modeSeq { "Seq" }, modeBoth { "Both" };
    juce::TextButton routeLayer { "Layer" }, routeSplit { "Split" };
    juce::TextButton partButtons[2];
    juce::TextButton pageButtons[4];
    juce::TextButton playButton { "Play" }, keysButton { "Keys" };
    juce::TextButton octDown { "-" }, octUp { "+" };
    juce::TextButton distButton { "Dist" }, syncButton { "Sync" };
    juce::TextButton accentButton { "Accent" }, glideButton { "Glide" };
    juce::TextButton saveButton { "Save .mid" };
    juce::Slider noteSlider, gateSlider;
    juce::Label noteLabel, gateLabel, noteReadout;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<StepKeys> steps;
    std::unique_ptr<DragButton> drag1, drag2, dragBoth;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> partSliders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> partButtonsAttach;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> globalSliders;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> runAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> layerAttach;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> oscArea, filterArea, ampArea, modArea, fxArea, seqArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EraEditor)
};
