#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
const juce::Colour kBackground { 0xff16121c };
const juce::Colour kPanel { 0xff221b2e };
const juce::Colour kAccent { 0xff9b6cff };
const juce::Colour kText { 0xffe8e2f4 };
} // namespace

ReverbXAudioProcessorEditor::ReverbXAudioProcessorEditor (ReverbXAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), apvts (p.apvts)
{
    setSize (760, 480);

    modeLabel.setText ("MODE", juce::dontSendNotification);
    modeLabel.setJustificationType (juce::Justification::centredLeft);
    modeLabel.setColour (juce::Label::textColourId, kText.withAlpha (0.7f));
    addAndMakeVisible (modeLabel);

    modeBox.addItemList ({ "Room", "Plate 1", "Plate 2", "Hall", "Shimmer" }, 1);
    modeBox.setColour (juce::ComboBox::backgroundColourId, kPanel);
    modeBox.setColour (juce::ComboBox::outlineColourId, kAccent.withAlpha (0.5f));
    modeBox.setColour (juce::ComboBox::textColourId, kText);
    modeBox.setColour (juce::ComboBox::arrowColourId, kAccent);
    addAndMakeVisible (modeBox);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        apvts, "mode", modeBox);

    // 0..13: space, decay, pre-delay, damp, low cut, high cut, width, shimmer,
    //        pulse, pulse rate, ducking, clean, mix, output
    addKnob (knobs[0], "size", "SIZE");
    addKnob (knobs[1], "decay", "DECAY");
    addKnob (knobs[2], "predelay", "PRE-DELAY");
    addKnob (knobs[3], "damp", "DAMP");
    addKnob (knobs[4], "lowcut", "LOW CUT");
    addKnob (knobs[5], "highcut", "HIGH CUT");
    addKnob (knobs[6], "width", "WIDTH");
    addKnob (knobs[7], "shimmer", "SHIMMER");
    addKnob (knobs[8], "pulse", "PULSE");
    addKnob (knobs[9], "pulserate", "PULSE RATE");
    addKnob (knobs[10], "ducking", "DUCKING");
    addKnob (knobs[11], "clean", "CLEAN");
    addKnob (knobs[12], "mix", "MIX");
    addKnob (knobs[13], "output", "OUTPUT");
}

void ReverbXAudioProcessorEditor::addKnob (Knob& k, const juce::String& parameterId, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, kPanel.brighter (0.12f));
    k.slider.setColour (juce::Slider::thumbColourId, kText);
    k.slider.setColour (juce::Slider::textBoxTextColourId, kText);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, kText.withAlpha (0.65f));
    k.label.setFont (juce::Font (juce::FontOptions (11.0f)));
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, parameterId, k.slider);
}

void ReverbXAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBackground);

    g.setColour (kPanel);
    g.fillRoundedRectangle (getLocalBounds().reduced (12).toFloat(), 12.0f);

    auto header = getLocalBounds().reduced (12).removeFromTop (54).reduced (18, 8);
    g.setColour (kText);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText ("ReverbX", header, juce::Justification::centredLeft);

    g.setColour (kAccent.withAlpha (0.8f));
    g.drawHorizontalLine (70, 30.0f, (float) getWidth() - 30.0f);
}

void ReverbXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (30, 18);
    area.removeFromTop (44);   // title

    auto modeRow = area.removeFromTop (46);
    modeLabel.setBounds (modeRow.removeFromLeft (60).withSizeKeepingCentre (60, 20));
    modeBox.setBounds (modeRow.removeFromLeft (180).withSizeKeepingCentre (180, 26));

    area.removeFromTop (8);

    const int columns = 7;
    const int rows = 2;
    const int knobWidth = area.getWidth() / columns;
    const int knobHeight = area.getHeight() / rows;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int col = i % columns;
        const int row = i / columns;

        auto cell = juce::Rectangle<int> (area.getX() + col * knobWidth,
                                          area.getY() + row * knobHeight,
                                          knobWidth, knobHeight).reduced (4);

        auto labelArea = cell.removeFromBottom (16);
        knobs[(size_t) i].label.setBounds (labelArea);
        knobs[(size_t) i].slider.setBounds (cell);
    }
}
