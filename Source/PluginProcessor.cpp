#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::StringArray pulseDivisions()
{
    return { "1/1", "1/2", "1/2D", "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T",
             "1/16", "1/16D", "1/16T", "1/32" };
}

float divisionInBeats (int index)
{
    const float beats[] = { 4.0f, 2.0f, 3.0f, 1.0f, 1.5f, 2.0f / 3.0f,
                            0.5f, 0.75f, 1.0f / 3.0f,
                            0.25f, 0.375f, 0.1666667f, 0.125f };
    return beats[juce::jlimit (0, 12, index)];
}
} // namespace

ReverbXAudioProcessor::ReverbXAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    for (int i = 0; i < 128; ++i) { noteVel[(size_t) i].store (0); noteOnEvent[(size_t) i].store (0); }
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbXAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "mode", 1 }, "Mode",
        StringArray { "Room", "Plate 1", "Plate 2", "Hall", "Shimmer" }, 3));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "geom", 1 }, "Shape",
        StringArray { "Cube", "Cylinder", "Sphere", "Room" }, 3));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "predelay", 1 }, "Pre-Delay", NormalisableRange<float> (0.0f, 250.0f, 0.1f), 28.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "decay", 1 }, "Decay", NormalisableRange<float> (0.2f, 60.0f, 0.01f, 0.32f), 9.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "size", 1 }, "Size", NormalisableRange<float> (0.0f, 1.0f), 0.7f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "diffusion", 1 }, "Diffusion", NormalisableRange<float> (0.0f, 1.0f), 0.7f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "modrate", 1 }, "Mod Rate", NormalisableRange<float> (0.02f, 6.0f, 0.001f, 0.45f), 0.8f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "moddepth", 1 }, "Mod Depth", NormalisableRange<float> (0.0f, 1.0f), 0.32f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 0.5f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "lowcut", 1 }, "Low Cut", NormalisableRange<float> (20.0f, 800.0f, 1.0f, 0.4f), 80.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "highcut", 1 }, "High Cut", NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.3f), 9000.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "ducking", 1 }, "Ducking", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "shimmer", 1 }, "Shimmer", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "pulse", 1 }, "Sidechain", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "air", 1 }, "Air", NormalisableRange<float> (0.0f, 1.0f), 0.35f));

    // Sidechain advanced
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "scattack", 1 }, "SC Attack", NormalisableRange<float> (1.0f, 100.0f, 0.1f, 0.4f), 10.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "screlease", 1 }, "SC Release", NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 200.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "scthreshold", 1 }, "SC Threshold", NormalisableRange<float> (0.0f, 1.0f), 0.1f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "scration", 1 }, "SC Ratio", NormalisableRange<float> (1.0f, 20.0f, 0.1f, 0.4f), 4.0f));

    // Dry / Wet / Drive
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "drygain", 1 }, "Dry", NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "wetgain", 1 }, "Wet", NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    // Wet EQ bands
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqlfreq", 1 }, "EQ Low Freq", NormalisableRange<float> (20.0f, 1000.0f, 1.0f, 0.4f), 200.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqlgain", 1 }, "EQ Low Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm1freq", 1 }, "EQ Mid1 Freq", NormalisableRange<float> (100.0f, 8000.0f, 1.0f, 0.35f), 800.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm1gain", 1 }, "EQ Mid1 Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm1q", 1 }, "EQ Mid1 Q", NormalisableRange<float> (0.3f, 10.0f, 0.01f, 0.4f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm2freq", 1 }, "EQ Mid2 Freq", NormalisableRange<float> (100.0f, 16000.0f, 1.0f, 0.35f), 3000.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm2gain", 1 }, "EQ Mid2 Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqm2q", 1 }, "EQ Mid2 Q", NormalisableRange<float> (0.3f, 10.0f, 0.01f, 0.4f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqhfreq", 1 }, "EQ High Freq", NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.35f), 8000.0f));
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "eqhgain", 1 }, "EQ High Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "pulsesync", 1 }, "Pulse Sync", true));

    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { "pulsediv", 1 }, "Pulse Division", pulseDivisions(), 2));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "pulserate", 1 }, "Pulse Rate", NormalisableRange<float> (0.05f, 8.0f, 0.01f, 0.4f), 1.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "clean", 1 }, "Clean", NormalisableRange<float> (0.0f, 1.0f), 0.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "damp", 1 }, "Damp", NormalisableRange<float> (0.0f, 1.0f), 0.35f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "width", 1 }, "Width", NormalisableRange<float> (0.0f, 2.0f), 1.0f));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));

    return layout;
}

reverbx::Params ReverbXAudioProcessor::getParams() const
{
    reverbx::Params p;
    p.mode = (int) apvts.getRawParameterValue ("mode")->load();
    p.predelayMs = apvts.getRawParameterValue ("predelay")->load();
    p.decay = apvts.getRawParameterValue ("decay")->load();
    p.size = apvts.getRawParameterValue ("size")->load();
    p.diffusion = apvts.getRawParameterValue ("diffusion")->load();
    p.modRateHz = apvts.getRawParameterValue ("modrate")->load();
    p.modDepth = apvts.getRawParameterValue ("moddepth")->load();
    p.mix = apvts.getRawParameterValue ("mix")->load();
    p.lowCutHz = apvts.getRawParameterValue ("lowcut")->load();
    p.highCutHz = apvts.getRawParameterValue ("highcut")->load();
    p.ducking = apvts.getRawParameterValue ("ducking")->load();
    p.shimmer = apvts.getRawParameterValue ("shimmer")->load();
    p.pulse = apvts.getRawParameterValue ("pulse")->load();
    p.air = apvts.getRawParameterValue ("air")->load();
    p.scAttack = apvts.getRawParameterValue ("scattack")->load();
    p.scRelease = apvts.getRawParameterValue ("screlease")->load();
    p.scThreshold = apvts.getRawParameterValue ("scthreshold")->load();
    p.scRatio = apvts.getRawParameterValue ("scration")->load();
    p.dryGain = apvts.getRawParameterValue ("drygain")->load();
    p.wetGain = apvts.getRawParameterValue ("wetgain")->load();
    p.drive = apvts.getRawParameterValue ("drive")->load();
    p.eqLowFreq = apvts.getRawParameterValue ("eqlfreq")->load();
    p.eqLowGain = apvts.getRawParameterValue ("eqlgain")->load();
    p.eqMid1Freq = apvts.getRawParameterValue ("eqm1freq")->load();
    p.eqMid1Gain = apvts.getRawParameterValue ("eqm1gain")->load();
    p.eqMid1Q = apvts.getRawParameterValue ("eqm1q")->load();
    p.eqMid2Freq = apvts.getRawParameterValue ("eqm2freq")->load();
    p.eqMid2Gain = apvts.getRawParameterValue ("eqm2gain")->load();
    p.eqMid2Q = apvts.getRawParameterValue ("eqm2q")->load();
    p.eqHighFreq = apvts.getRawParameterValue ("eqhfreq")->load();
    p.eqHighGain = apvts.getRawParameterValue ("eqhgain")->load();
    p.clean = apvts.getRawParameterValue ("clean")->load();
    p.damp = apvts.getRawParameterValue ("damp")->load();
    p.width = apvts.getRawParameterValue ("width")->load();
    p.output = apvts.getRawParameterValue ("output")->load();

    const bool sync = apvts.getRawParameterValue ("pulsesync")->load() > 0.5f;
    if (sync)
    {
        const int div = (int) apvts.getRawParameterValue ("pulsediv")->load();
        p.pulseHz = (lastBpm / 60.0f) / divisionInBeats (div);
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
    // Track MIDI notes for particle visualization
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            const int n = msg.getNoteNumber();
            if (n >= 0 && n < 128)
            {
                noteVel[(size_t) n].store (msg.getVelocity());
                noteOnEvent[(size_t) n].store (msg.getVelocity());
            }
        }
        else if (msg.isNoteOff())
        {
            const int n = msg.getNoteNumber();
            if (n >= 0 && n < 128)
                noteVel[(size_t) n].store (0);
        }
    }

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (auto* playHead = getPlayHead())
        if (auto position = playHead->getPosition())
            if (auto bpm = position->getBpm())
                if (*bpm > 1.0) lastBpm = (float) *bpm;

    if (apvts.getRawParameterValue ("bypass")->load() > 0.5f)
        return;

    if (numChannels >= 1 && numSamples > 0)
        dryLevel.store (buffer.getRMSLevel (0, 0, numSamples));

    auto p = getParams();
    p.pulseHz = juce::jlimit (0.02f, 20.0f, p.pulseHz);

    if (numChannels >= 2)
    {
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples, p);
    }
    else if (numChannels == 1)
    {
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (0), numSamples, p);
    }

    if (numChannels >= 1 && numSamples > 0)
    {
        float sum = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            sum += buffer.getRMSLevel (ch, 0, numSamples);

        tailLevel.store (sum / (float) numChannels);
    }
}

float ReverbXAudioProcessor::getSCGainReduction() const
{
    return engine.getGainReduction();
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
