#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <array>

#include "reverbx/ReverbXCore.h"

class ReverbXAudioProcessor : public juce::AudioProcessor
{
public:
    ReverbXAudioProcessor();
    ~ReverbXAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MUSART REVERB"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // MIDI note tracking for particle visualization (thread-safe, audio->UI)
    std::array<std::atomic<int>, 128> noteVel;
    // One-shot note-on events for particle bursts (consumed by UI)
    std::array<std::atomic<int>, 128> noteOnEvent;

    int getNoteVel (int note) const { if (note < 0 || note > 127) return 0; return noteVel[(size_t) note].load(); }
    int consumeNoteOn (int note) { if (note < 0 || note > 127) return 0; return noteOnEvent[(size_t) note].exchange (0); }

    reverbx::Params getParams() const;

    // Level of the tail and of the dry signal, used by the editor wave display.
    float getTailLevel() const { return tailLevel.load(); }
    float getDryLevel() const { return dryLevel.load(); }
    float getSCGainReduction() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    reverbx::Engine engine;
    float lastBpm = 120.0f;

    std::atomic<float> tailLevel { 0.0f };
    std::atomic<float> dryLevel { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbXAudioProcessor)
};
