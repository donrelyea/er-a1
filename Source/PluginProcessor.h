#pragma once

#include "Synth/Voice.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <array>

class EraAudioProcessor : public juce::AudioProcessor
{
public:
    EraAudioProcessor();
    ~EraAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ER-A1"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    era::Step getStep (int part, int index) const;
    void setStep (int part, int index, era::Step step);
    bool atOriginalValue() const;
    int getPlayhead() const noexcept { return playhead.load(); }
    float getPartMeter (int part) const noexcept { return meters[juce::jlimit (0, 1, part)].load(); }
    float getLiveTempo() const noexcept { return liveBpm.load(); }
    bool isHostPlaying() const noexcept { return hostPlaying.load(); }

    void previewNote (int part, int note, bool on);
    bool writeMidiFile (int which, const juce::File& dest);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void cacheParameters();
    void applyPatch (int index);
    void setPlain (const juce::String& id, float plain);
    float readPlain (const char* id) const;
    float readPart (int part, const char* leaf) const;
    era::PartSound readSound (int part) const;
    void releaseSequencerNotes();
    void silenceVoices();

    juce::RangedAudioParameter* findParam (const juce::String& id) const;

    mutable juce::SpinLock seqLock;
    era::PartSeq seq[2];
    int program = 0;
    bool applying = false;
    bool prepared = false;
    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    double expectedPpq = 0.0;
    bool prevRun = false;
    int lastMode = 0;
    int lastStep = -1;
    double gateOffPpq[2] = { -1.0, -1.0 };
    bool seqHeld[2] = { false, false };
    int seqNote[2] = { -1, -1 };
    int holdStep[2] = { 0, 0 };
    float bendSemi[2] = { 0.f, 0.f };
    bool sustainDown[2] = { false, false };

    era::Voice voices[2];

    struct Preview
    {
        int part = 0;
        int note = 60;
        int on = 0;
    };
    Preview preview[128];
    std::atomic<int> previewWrite { 0 };
    std::atomic<int> previewRead { 0 };

    std::atomic<int> playhead { -1 };
    std::atomic<float> meters[2] { 0.f, 0.f };
    std::atomic<float> liveBpm { 120.f };
    std::atomic<bool> hostPlaying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EraAudioProcessor)
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
