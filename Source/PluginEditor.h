#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

class ReverbXAudioProcessor;

// Shared look: deep dark + purple + blue, 3D styling.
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

    static juce::Colour background() { return juce::Colour (0xff05060f); }
    static juce::Colour panel() { return juce::Colour (0xff0b0d1a); }
    static juce::Colour glass() { return juce::Colour (0xff12152a); }
    static juce::Colour accent() { return juce::Colour (0xff8b5cf6); }   // purple
    static juce::Colour accent2() { return juce::Colour (0xff3b82f6); }  // blue
    static juce::Colour accentSoft() { return juce::Colour (0xffc084fc); }
    static juce::Colour text() { return juce::Colour (0xfff1f5f9); }
    static juce::Colour dimText() { return juce::Colour (0xff94a3b8); }
};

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

// 3D cube mixer: cube-shaped, animated liquid inside, drag vertically to set Mix.
class CubeMixer : public juce::Component, private juce::Timer
{
public:
    CubeMixer (juce::AudioProcessorValueTreeState& apvts);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    float mixValue() const;
    void setMix (float v);

    juce::AudioProcessorValueTreeState& apvts;
    float phase = 0.0f;
    float rotY = 0.0f;
    float dragStartY = 0.0f;
    float dragStartMix = 0.5f;
};

// FabFilter-style wet EQ display with draggable nodes + presets.
class EQDisplay : public juce::Component, private juce::Timer
{
public:
    EQDisplay (juce::AudioProcessorValueTreeState& apvts);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void applyPreset (int index);

private:
    void timerCallback() override;
    void nodePosition (int node, float& x, float& y) const;
    int hitNode (float x, float y) const;
    float xToFreq (float x) const;
    float yToGain (float y) const;
    float freqToX (float freq) const;
    float gainToY (float gain) const;

    juce::AudioProcessorValueTreeState& apvts;
    int draggingNode = -1;
    float phase = 0.0f;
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
    void applyEQPreset (int index);
    void updateModeButtons();

    juce::AudioProcessorValueTreeState& apvts;
    ReverbXLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::ComboBox eqPresetBox;
    juce::ComboBox pulseDivBox;
    juce::ToggleButton pulseSyncButton { "SYNC" };
    juce::TextButton bypassButton { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pulseSyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pulseDivAttachment;

    WaveDisplay wave;
    CubeMixer cubeMixer;
    EQDisplay eqDisplay;

    std::array<juce::TextButton, 5> modeButtons;
    int currentMode = -1;
    float bgPhase = 0.0f;

    Capsule preDelay, decay, size, diffusion, modRate, modDepth;
    Capsule ducking, shimmer, pulse, pulseRate, clean, air, output;
    Capsule damp, width;

    std::unique_ptr<ToneCurve> lowCurve, highCurve;

    juce::Label titleLabel, presetCaption, eqCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbXAudioProcessorEditor)
};
