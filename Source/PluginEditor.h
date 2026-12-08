#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

class ReverbXAudioProcessor;

// Shared look: dark panels, ice-blue accent, capsule sliders.
class ReverbXLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ReverbXLookAndFeel();

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           const juce::Slider::SliderStyle, juce::Slider&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    static juce::Colour background() { return juce::Colour (0xff080b12); }
    static juce::Colour panel() { return juce::Colour (0xff0e1420); }
    static juce::Colour glass() { return juce::Colour (0xff141c2b); }
    static juce::Colour accent() { return juce::Colour (0xff3fa9ff); }
    static juce::Colour accentSoft() { return juce::Colour (0xff6fd6ff); }
    static juce::Colour text() { return juce::Colour (0xffe8f1fb); }
    static juce::Colour dimText() { return juce::Colour (0xff8fa3bd); }
};

// Layered tail display, fed by the processor level.
class WaveDisplay : public juce::Component, private juce::Timer
{
public:
    explicit WaveDisplay (ReverbXAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    ReverbXAudioProcessor& processor;
    float level = 0.0f;
    float phase = 0.0f;
};

// Filter response drawing for the low cut and high cut knobs.
class ToneCurve : public juce::Component
{
public:
    ToneCurve (juce::RangedAudioParameter& parameter, bool isLowCut, const juce::String& caption);
    void paint (juce::Graphics&) override;

private:
    juce::RangedAudioParameter& param;
    bool lowCut;
    juce::String title;
};

class ReverbXAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ReverbXAudioProcessorEditor (ReverbXAudioProcessor&);
    ~ReverbXAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Capsule
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;

    void addCapsule (Capsule& c, const juce::String& id, const juce::String& name);
    void setPlainValue (const juce::String& id, float value);
    void applyPreset (int index);
    void updateModeButtons();

    ReverbXAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    ReverbXLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::TextButton bypassButton { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    WaveDisplay wave;

    std::array<juce::TextButton, 5> modeButtons;
    int currentMode = -1;

    Capsule preDelay, decay, size, diffusion, modRate, modDepth, mix;
    Capsule ducking, shimmer, pulse, pulseRate, clean, output;

    std::unique_ptr<ToneCurve> lowCurve, highCurve;

    juce::Label titleLabel, presetCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbXAudioProcessorEditor)
};
