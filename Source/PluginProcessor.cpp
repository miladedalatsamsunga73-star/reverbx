#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::StringArray pulseDivisions()
{
    return { "1/1", "1/2", "1/4", "1/8", "1/16" };
}

// Cycle length of each division in quarter notes.
float divisionInBeats (int index)
{
    const float beats[] = { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    return beats[juce::jlimit (0, 4, index)];
}
} // namespace

ReverbXAudioProcessor::ReverbXAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbXAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "mode", 1 }, "Mode",
        StringArray { "Room", "Plate 1", "Plate 2", "Hall", "Shimmer" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "size", 1 }, "Size", NormalisableRange<float> (0.0f, 1.0f), 0.7f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "decay", 1 }, "Decay", NormalisableRange<float> (0.2f, 20.0f, 0.01f, 0.35f), 3.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "predelay", 1 }, "Pre-Delay", NormalisableRange<float> (0.0f, 250.0f, 0.1f), 20.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "damp", 1 }, "Damp", NormalisableRange<float> (0.0f, 1.0f), 0.35f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "lowcut", 1 }, "Low Cut", NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.4f), 120.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "highcut", 1 }, "High Cut", NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.3f), 12000.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "width", 1 }, "Width", NormalisableRange<float> (0.0f, 2.0f), 1.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "shimmer", 1 }, "Shimmer", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "pulse", 1 }, "Pulse", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "pulsesync", 1 }, "Pulse Sync", true));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "pulsediv", 1 }, "Pulse Division", pulseDivisions(), 2));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "pulserate", 1 }, "Pulse Rate", NormalisableRange<float> (0.05f, 8.0f, 0.01f, 0.4f), 1.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "ducking", 1 }, "Ducking", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "clean", 1 }, "Clean", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 0.35f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    return layout;
}

reverbx::Params ReverbXAudioProcessor::getParams() const
{
    reverbx::Params p;
    p.mode = (int) apvts.getRawParameterValue ("mode")->load();
    p.size = apvts.getRawParameterValue ("size")->load();
    p.decay = apvts.getRawParameterValue ("decay")->load();
    p.predelayMs = apvts.getRawParameterValue ("predelay")->load();
    p.damp = apvts.getRawParameterValue ("damp")->load();
    p.lowCutHz = apvts.getRawParameterValue ("lowcut")->load();
    p.highCutHz = apvts.getRawParameterValue ("highcut")->load();
    p.width = apvts.getRawParameterValue ("width")->load();
    p.shimmer = apvts.getRawParameterValue ("shimmer")->load();
    p.pulse = apvts.getRawParameterValue ("pulse")->load();
    p.ducking = apvts.getRawParameterValue ("ducking")->load();
    p.clean = apvts.getRawParameterValue ("clean")->load();
    p.mix = apvts.getRawParameterValue ("mix")->load();
    p.output = apvts.getRawParameterValue ("output")->load();

    const bool sync = apvts.getRawParameterValue ("pulsesync")->load() > 0.5f;
    if (sync)
    {
        const int div = (int) apvts.getRawParameterValue ("pulsediv")->load();
        const float beats = divisionInBeats (div);
        p.pulseHz = (lastBpm / 60.0f) / beats;
    }
    else
    {
        p.pulseHz = apvts.getRawParameterValue ("pulserate")->load();
    }

    return p;
}

void ReverbXAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (0);
}

bool ReverbXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();
    return main == juce::AudioChannelSet::stereo() || main == juce::AudioChannelSet::mono();
}

void ReverbXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (auto* playHead = getPlayHead())
        if (auto position = playHead->getPosition())
            if (auto bpm = position->getBpm())
                if (*bpm > 1.0) lastBpm = (float) *bpm;

    auto p = getParams();
    p.pulseHz = juce::jlimit (0.02f, 20.0f, p.pulseHz);
    lastPulseHz = p.pulseHz;

    if (numChannels >= 2)
    {
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples, p);
    }
    else if (numChannels == 1)
    {
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (0), numSamples, p);
    }
}

juce::AudioProcessorEditor* ReverbXAudioProcessor::createEditor()
{
    return new ReverbXAudioProcessorEditor (*this);
}

void ReverbXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ReverbXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReverbXAudioProcessor();
}
