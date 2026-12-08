#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

class ReverbXAudioProcessor;

class ReverbXAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ReverbXAudioProcessorEditor (ReverbXAudioProcessor&);
    ~ReverbXAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (Knob& k, const juce::String& parameterId, const juce::String& text);

    ReverbXAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    juce::ComboBox modeBox;
    juce::Label modeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;

    std::array<Knob, 14> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbXAudioProcessorEditor)
};
