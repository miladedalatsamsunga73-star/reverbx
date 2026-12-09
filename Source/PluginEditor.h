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
    // Vivid accents for EQ bands and UI highlights
    static juce::Colour cyan() { return juce::Colour (0xff22d3ee); }
    static juce::Colour magenta() { return juce::Colour (0xffec4899); }
    static juce::Colour amber() { return juce::Colour (0xfff59e0b); }
    static juce::Colour green() { return juce::Colour (0xff34d399); }
    static juce::Colour pink() { return juce::Colour (0xfff472b6); }
    static juce::Colour orange() { return juce::Colour (0xfff97316); }
    static juce::Colour teal() { return juce::Colour (0xff2dd4bf); }
    static juce::Colour violet() { return juce::Colour (0xffa78bfa); }
    static juce::Colour rose() { return juce::Colour (0xfff43f5e); }
    static juce::Colour gold() { return juce::Colour (0xfffbbf24); }
    static juce::Colour lime() { return juce::Colour (0xffa3e635); }
    static juce::Colour sky() { return juce::Colour (0xff38bdf8); }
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

class ParticleField : public juce::Component, private juce::Timer
{
public:
    explicit ParticleField (ReverbXAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    ReverbXAudioProcessor& processor;
    struct Particle { float x, y, vx, vy, life, size; juce::Colour col; };
    std::vector<Particle> particles;
    std::array<bool, 128> wasActive {};
    float audioLevel = 0.0f;
};

class FreqCutRange : public juce::Component
{
public:
    FreqCutRange (juce::AudioProcessorValueTreeState& apvts);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    int dragging = 0; // 0 none, 1 low, 2 high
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

// 3D room cube: size scales the room, liquid level = reverb intensity (mix).
class CubeMixer : public juce::Component, private juce::Timer
{
public:
    CubeMixer (juce::AudioProcessorValueTreeState& apvts);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    float mixValue() const;
    void setMix (float v);
    float sizeValue() const;
    void setSize (float v);
    int currentMode() const;
    int currentShape() const;
    void setShape (int v);

    juce::AudioProcessorValueTreeState& apvts;
    float phase = 0.0f;
    float rotY = 0.0f;
    float dragStartY = 0.0f;
    float dragStartMix = 0.5f;
    float dragStartX = 0.0f;
    float dragStartSize = 0.7f;
    int dragMode = 0; // 0 undecided, 1 mix, 2 size
    bool shapeDrag = false;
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
    // Left/right cut faders (low-cut / high-cut frequency)
    float leftFaderX() const;
    float rightFaderX() const;
    juce::Rectangle<float> leftFaderBounds() const;
    juce::Rectangle<float> rightFaderBounds() const;
    int hitNode (float x, float y) const;
    float xToFreq (float x) const;
    float yToGain (float y) const;
    float freqToX (float freq) const;
    float gainToY (float gain) const;

    juce::AudioProcessorValueTreeState& apvts;
    int draggingNode = -1;
    int draggingCut = 0; // 0 none, 1 left (lowcut), 2 right (highcut)
    float phase = 0.0f;
};

class LogoComponent : public juce::Component, private juce::Timer
{
public:
    LogoComponent();
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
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
    ParticleField particles;
    CubeMixer cubeMixer;
    EQDisplay eqDisplay;
    FreqCutRange freqCut;

    std::array<juce::TextButton, 5> modeButtons;
    std::array<juce::TextButton, 4> shapeButtons;
    int currentMode = -1;
    float bgPhase = 0.0f;

    Capsule preDelay, decay, size, diffusion, modRate, modDepth;
    Capsule ducking, shimmer, pulse, pulseRate, clean, air, output;
    Capsule damp, width;
    Capsule scAttack, scRelease, scThreshold, scRatio;
    Capsule dry, wet, drive;

    std::unique_ptr<ToneCurve> lowCurve, highCurve;

    juce::Label titleLabel, presetCaption, eqCaption, scGRLabel;
    juce::GroupComponent sidechainGroup { "SIDECHAIN", "SIDECHAIN" };
    LogoComponent logo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbXAudioProcessorEditor)
};
