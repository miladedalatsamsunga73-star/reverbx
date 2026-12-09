#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>

namespace
{
constexpr int kWidth = 980;
constexpr int kHeight = 700;
constexpr int kCapsuleHeight = 46;

void setupCapsule (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
}

juce::String formatHz (float hz)
{
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, 1) + " kHz";

    return juce::String ((int) hz) + " Hz";
}
} // namespace

//==============================================================================
ReverbXLookAndFeel::ReverbXLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, glass());
    setColour (juce::ComboBox::outlineColourId, accent().withAlpha (0.45f));
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::arrowColourId, accent());
    setColour (juce::ComboBox::focusedOutlineColourId, accent());
    setColour (juce::PopupMenu::backgroundColourId, glass());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent().withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::Label::textColourId, text());
    setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
}

void ReverbXLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float, float,
                                           const juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
        return;
    }

    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float radius = juce::jmin (bounds.getHeight() * 0.5f, 12.0f);

    // inner shadow
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (glass());
    g.fillRoundedRectangle (bounds.reduced (1.0f), radius - 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);

    auto fill = bounds.withWidth (juce::jmax (2.0f, sliderPos - bounds.getX()));
    if (fill.getWidth() > 1.0f)
    {
        g.setGradientFill (juce::ColourGradient (accent().withAlpha (0.85f), bounds.getX(), bounds.getY(),
                                                 accentSoft().withAlpha (0.35f), bounds.getRight(), bounds.getY(),
                                                 false));
        g.fillRoundedRectangle (fill, radius);
        // glow at the knob position
        g.setColour (accentSoft().withAlpha (0.6f));
        g.fillEllipse (sliderPos - 4.0f, bounds.getCentreY() - 4.0f, 8.0f, 8.0f);
    }

    auto textArea = bounds.reduced (16.0f, 0.0f);
    g.setColour (text());
    g.setFont (juce::Font (juce::FontOptions (13.5f, juce::Font::bold)));
    g.drawText (slider.getName().toUpperCase(), textArea.toNearestInt(),
                juce::Justification::centredLeft, false);

    g.setColour (text());
    g.setFont (juce::Font (juce::FontOptions (13.5f, juce::Font::bold)));
    g.drawText (slider.getTextFromValue (slider.getValue()), textArea.toNearestInt(),
                juce::Justification::centredRight, false);
}

void ReverbXLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPosProportional, float, float, juce::Slider&)
{
    auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float diameter = juce::jmin (area.getWidth(), area.getHeight());
    area = area.withSizeKeepingCentre (diameter, diameter);
    const float radius = diameter * 0.5f;
    const float cx = area.getCentreX();
    const float cy = area.getCentreY();

    const float t = (float) juce::Time::getMillisecondCounter() * 0.001f;

    // animated outer glow rings
    for (int r = 0; r < 3; ++r)
    {
        const float rr = radius + 6.0f + (float) r * 9.0f + 4.0f * std::sin (t * 1.7f + (float) r);
        g.setColour (accent().withAlpha (0.08f - (float) r * 0.02f));
        g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.2f);
    }

    // rotating arc segments
    {
        juce::Path arc;
        const float start = t * 1.2f;
        for (int i = 0; i < 6; ++i)
        {
            const float a0 = start + (float) i * 1.047f;
            const float a1 = a0 + 0.6f;
            arc.addArc (cx - (radius + 2.0f), cy - (radius + 2.0f),
                        (radius + 2.0f) * 2.0f, (radius + 2.0f) * 2.0f,
                        a0, a1, true);
        }
        g.setColour (accentSoft().withAlpha (0.55f));
        g.strokePath (arc, juce::PathStrokeType (2.0f));
    }

    juce::Path circle;
    circle.addEllipse (area);

    // background with radial gradient
    g.setGradientFill (juce::ColourGradient (panel().brighter (0.12f), cx, cy - radius,
                                             panel().darker (0.6f), cx, cy + radius, false));
    g.fillPath (circle);

    {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (circle);

        const float level = juce::jlimit (0.0f, 1.0f, sliderPosProportional);
        const float top = area.getBottom() - diameter * level;

        g.setGradientFill (juce::ColourGradient (accent().brighter (0.25f), area.getCentreX(), top,
                                                 accent().darker (0.55f), area.getCentreX(), area.getBottom(),
                                                 false));
        g.fillRect (juce::Rectangle<float> (area.getX(), top, area.getWidth(), area.getBottom() - top));

        // animated particles inside
        for (int i = 0; i < 12; ++i)
        {
            const float a = t * 0.9f + (float) i * 0.524f;
            const float rr2 = radius * 0.6f * (0.3f + 0.7f * (0.5f + 0.5f * std::sin (t + (float) i)));
            const float px = cx + rr2 * std::cos (a);
            const float py = cy + rr2 * std::sin (a);
            g.setColour (accentSoft().withAlpha (0.5f));
            g.fillEllipse (px - 2.0f, py - 2.0f, 4.0f, 4.0f);
        }
    }

    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (area.reduced (0.5f), 1.5f);

    // value text with glow
    g.setColour (accent().withAlpha (0.35f));
    g.setFont (juce::Font (juce::FontOptions (diameter * 0.20f, juce::Font::bold)));
    g.drawText (juce::String (juce::roundToInt (sliderPosProportional * 100.0f)) + "%",
                area.toNearestInt().translated (0, 1), juce::Justification::centred, false);
    g.setColour (text());
    g.drawText (juce::String (juce::roundToInt (sliderPosProportional * 100.0f)) + "%",
                area.toNearestInt(), juce::Justification::centred, false);
}

void ReverbXLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                               const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    const float radius = bounds.getHeight() * 0.5f;

    if (on)
    {
        // outer glow
        g.setColour (accent().withAlpha (0.25f));
        g.fillRoundedRectangle (bounds.expanded (3.0f), radius + 3.0f);
        g.setGradientFill (juce::ColourGradient (accent().withAlpha (0.9f), bounds.getX(), bounds.getY(),
                                                 accentSoft().withAlpha (0.6f), bounds.getRight(),
                                                 bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (accentSoft().withAlpha (0.9f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.03f));
        g.fillRoundedRectangle (bounds, radius);

        g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.18f : 0.08f));
        g.drawRoundedRectangle (bounds, radius, 1.0f);
    }

    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.fillRoundedRectangle (bounds, radius);
    }
}

juce::Font ReverbXLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::FontOptions (juce::jmin (15.0f, (float) buttonHeight * 0.42f), juce::Font::bold));
}

//==============================================================================
WaveDisplay::WaveDisplay (ReverbXAudioProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void WaveDisplay::timerCallback()
{
    const float target = juce::jlimit (0.0f, 1.0f, processor.getTailLevel() * 3.5f);
    level += (target - level) * 0.25f;
    phase += 0.055f;
    if (phase > 6.2831853f) phase -= 6.2831853f;
    repaint();
}

void WaveDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (ReverbXLookAndFeel::background().brighter (0.04f));
    g.fillRoundedRectangle (bounds, 14.0f);

    // soft radial glow behind the tail
    {
        juce::ColourGradient glow (ReverbXLookAndFeel::accent().withAlpha (0.18f), bounds.getCentreX(),
                                  bounds.getCentreY(), juce::Colours::transparentBlack, bounds.getX(),
                                  bounds.getY(), true);
        g.setGradientFill (glow);
        g.fillRoundedRectangle (bounds, 14.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 14.0f, 1.0f);

    juce::Graphics::ScopedSaveState saved (g);
    juce::Path clip;
    clip.addRoundedRectangle (bounds, 14.0f);
    g.reduceClipRegion (clip);

    const float amplitude = 6.0f + level * bounds.getHeight() * 0.42f;
    const float centreY = bounds.getCentreY();

    for (int layer = 0; layer < 9; ++layer)
    {
        const float offset = (float) layer - 4.0f;
        const float alpha = 0.55f - std::abs (offset) * 0.075f;

        juce::Path path;
        for (int px = 0; px < (int) bounds.getWidth(); px += 3)
        {
            const float t = (float) px / bounds.getWidth() * 6.2831853f * 1.15f;
            const float y = centreY
                            + offset * amplitude * 0.42f
                            + std::sin (t * 0.85f + phase + offset * 0.22f) * amplitude * 0.55f
                            + std::sin (t * 2.3f + phase * 1.4f + offset * 0.5f) * amplitude * 0.16f;

            if (px == 0) path.startNewSubPath (bounds.getX(), y);
            else path.lineTo (bounds.getX() + (float) px, y);
        }

        g.setColour (layer == 4 ? ReverbXLookAndFeel::accentSoft().withAlpha (0.85f)
                                : ReverbXLookAndFeel::accent().withAlpha (alpha));
        g.strokePath (path, juce::PathStrokeType (layer == 4 ? 1.8f : 1.2f));
    }
}

//==============================================================================
ToneCurve::ToneCurve (juce::RangedAudioParameter& parameter, bool isLowCut, const juce::String& caption)
    : param (parameter), lowCut (isLowCut), title (caption)
{
    setInterceptsMouseClicks (false, false);
}

void ToneCurve::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float normalised = juce::jlimit (0.0f, 1.0f, param.getValue());
    const float hz = param.getNormalisableRange().convertFrom0to1 (normalised);
    const float x = bounds.getX() + normalised * bounds.getWidth();

    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (title, getLocalBounds().removeFromTop (18), juce::Justification::centredLeft, false);
    g.setColour (ReverbXLookAndFeel::text());
    g.drawText (formatHz (hz), getLocalBounds().removeFromTop (18), juce::Justification::centredRight, false);

    auto plot = bounds.withTrimmedTop (22.0f);

    juce::Path path;
    const int steps = 48;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        float gain = 0.0f;

        if (lowCut)
            gain = 1.0f / (1.0f + std::pow (0.09f / juce::jmax (0.001f, t), 3.0f));
        else
            gain = 1.0f / (1.0f + std::pow (t / 0.92f, 6.0f));

        const float px = plot.getX() + t * plot.getWidth();
        const float py = plot.getBottom() - gain * plot.getHeight();

        if (i == 0) path.startNewSubPath (px, py);
        else path.lineTo (px, py);
    }

    g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.9f));
    g.strokePath (path, juce::PathStrokeType (1.8f));

    g.setColour (ReverbXLookAndFeel::accentSoft());
    g.fillEllipse (x - 4.0f, plot.getBottom() - 10.0f, 8.0f, 8.0f);
}

//==============================================================================
ReverbXAudioProcessorEditor::ReverbXAudioProcessorEditor (ReverbXAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), apvts (p.apvts), wave (p)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kHeight);

    titleLabel.setText ("MUSART REVERB", juce::dontSendNotification);
    titleLabel.setJustificationType (juce::Justification::centred);
    titleLabel.setColour (juce::Label::textColourId, ReverbXLookAndFeel::text());
    titleLabel.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    addAndMakeVisible (titleLabel);

    presetCaption.setText ("PRESET", juce::dontSendNotification);
    presetCaption.setJustificationType (juce::Justification::centredLeft);
    presetCaption.setColour (juce::Label::textColourId, ReverbXLookAndFeel::dimText());
    presetCaption.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    addAndMakeVisible (presetCaption);

    presetBox.addItemList ({ "Init", "Cinematic Hall", "Deep Space", "Dark Plate",
                             "Vocal Room", "Shimmer Cloud", "Cathedral 20s",
                             "Epic Trailer", "Dark Ambient", "Vocal Plate",
                             "Drum Room", "Airy Hall", "Frozen Cave" }, 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    bypassButton.setClickingTogglesState (true);
    bypassButton.setRadioGroupId (0);
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "bypass", bypassButton);

    addAndMakeVisible (wave);

    const juce::StringArray names { "ROOM", "PLATE 1", "PLATE 2", "HALL", "SHIMMER" };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = modeButtons[(size_t) i];
        b.setButtonText (names[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (4711);
        b.setColour (juce::TextButton::textColourOffId, ReverbXLookAndFeel::dimText());
        b.setColour (juce::TextButton::textColourOnId, ReverbXLookAndFeel::text());
        b.onClick = [this, i]
        {
            if (auto* param = apvts.getParameter ("mode"))
                param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }

    addCapsule (preDelay, "predelay", "PRE-DELAY");
    addCapsule (decay, "decay", "DECAY");
    addCapsule (size, "size", "SIZE");
    addCapsule (diffusion, "diffusion", "DIFFUSION");
    addCapsule (modRate, "modrate", "MOD RATE");
    addCapsule (modDepth, "moddepth", "MOD DEPTH");
    addCapsule (mix, "mix", "MIX");
    mix.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    mix.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);

    addCapsule (ducking, "ducking", "DUCKING");
    addCapsule (shimmer, "shimmer", "SHIMMER");
    addCapsule (pulse, "pulse", "SIDECHAIN");
    addCapsule (pulseRate, "pulserate", "SC RATE");
    addCapsule (clean, "clean", "CLEAN");
    addCapsule (air, "air", "AIR");
    addCapsule (output, "output", "OUTPUT");

    if (auto* lowParam = apvts.getParameter ("lowcut"))
        lowCurve = std::make_unique<ToneCurve> (*lowParam, true, "LOW CUT");
    if (auto* highParam = apvts.getParameter ("highcut"))
        highCurve = std::make_unique<ToneCurve> (*highParam, false, "HIGH CUT");

    if (lowCurve != nullptr) addAndMakeVisible (*lowCurve);
    if (highCurve != nullptr) addAndMakeVisible (*highCurve);

    updateModeButtons();
    startTimerHz (12);
}

void ReverbXAudioProcessorEditor::addCapsule (Capsule& c, const juce::String& id,
                                              const juce::String& name)
{
    setupCapsule (c.slider);
    c.slider.setName (name);

    if (id == "predelay") c.slider.setTextValueSuffix (" ms");
    else if (id == "decay") c.slider.setTextValueSuffix (" s");
    else if (id == "modrate" || id == "pulserate") c.slider.setTextValueSuffix (" Hz");
    else if (id == "output") c.slider.setTextValueSuffix (" dB");

    if (id == "predelay" || id == "output")
        c.slider.setNumDecimalPlacesToDisplay (1);
    else if (id == "decay")
        c.slider.setNumDecimalPlacesToDisplay (2);
    else if (id != "modrate" && id != "pulserate")
        c.slider.setNumDecimalPlacesToDisplay (2);

    addAndMakeVisible (c.slider);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        apvts, id, c.slider);
}

void ReverbXAudioProcessorEditor::setPlainValue (const juce::String& id, float value)
{
    if (auto* param = apvts.getParameter (id))
        param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 (value));
}

void ReverbXAudioProcessorEditor::applyPreset (int index)
{
    auto set = [this] (const juce::String& id, float v) { setPlainValue (id, v); };

    switch (index)
    {
        case 0:   // Init
            set ("mode", 3.0f); set ("predelay", 28.0f); set ("decay", 9.0f); set ("size", 0.7f);
            set ("diffusion", 0.7f); set ("modrate", 0.8f); set ("moddepth", 0.32f); set ("mix", 0.5f);
            set ("lowcut", 80.0f); set ("highcut", 9000.0f); set ("ducking", 0.0f); set ("shimmer", 0.0f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.35f); set ("width", 1.0f);
            set ("output", 0.0f); set ("air", 0.35f);
            break;

        case 1:   // Cinematic Hall
            set ("mode", 3.0f); set ("predelay", 48.0f); set ("decay", 18.0f); set ("size", 0.88f);
            set ("diffusion", 0.86f); set ("modrate", 0.42f); set ("moddepth", 0.5f); set ("mix", 0.55f);
            set ("lowcut", 55.0f); set ("highcut", 7200.0f); set ("ducking", 0.25f); set ("shimmer", 0.0f);
            set ("pulse", 0.0f); set ("clean", 0.1f); set ("damp", 0.28f); set ("width", 1.45f);
            set ("air", 0.4f);
            break;

        case 2:   // Deep Space
            set ("mode", 3.0f); set ("predelay", 85.0f); set ("decay", 38.0f); set ("size", 1.0f);
            set ("diffusion", 0.95f); set ("modrate", 0.22f); set ("moddepth", 0.62f); set ("mix", 0.62f);
            set ("lowcut", 42.0f); set ("highcut", 5600.0f); set ("ducking", 0.15f); set ("shimmer", 0.18f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.2f); set ("width", 1.7f);
            set ("air", 0.25f);
            break;

        case 3:   // Dark Plate
            set ("mode", 2.0f); set ("predelay", 14.0f); set ("decay", 6.5f); set ("size", 0.72f);
            set ("diffusion", 0.92f); set ("modrate", 1.1f); set ("moddepth", 0.3f); set ("mix", 0.45f);
            set ("lowcut", 160.0f); set ("highcut", 4600.0f); set ("damp", 0.72f); set ("width", 1.1f);
            set ("air", 0.2f);
            break;

        case 4:   // Vocal Room
            set ("mode", 0.0f); set ("predelay", 18.0f); set ("decay", 1.4f); set ("size", 0.45f);
            set ("diffusion", 0.6f); set ("modrate", 1.4f); set ("moddepth", 0.25f); set ("mix", 0.3f);
            set ("lowcut", 180.0f); set ("highcut", 9500.0f); set ("ducking", 0.65f); set ("clean", 0.4f);
            set ("damp", 0.4f); set ("width", 1.0f); set ("air", 0.5f);
            break;

        case 5:   // Shimmer Cloud
            set ("mode", 4.0f); set ("predelay", 36.0f); set ("decay", 26.0f); set ("size", 0.95f);
            set ("diffusion", 0.9f); set ("modrate", 0.3f); set ("moddepth", 0.55f); set ("mix", 0.6f);
            set ("lowcut", 120.0f); set ("highcut", 8000.0f); set ("shimmer", 0.55f);
            set ("damp", 0.3f); set ("width", 1.6f); set ("air", 0.45f);
            break;

        case 6:   // Cathedral 20s
            set ("mode", 3.0f); set ("predelay", 65.0f); set ("decay", 21.0f); set ("size", 1.0f);
            set ("diffusion", 0.9f); set ("modrate", 0.35f); set ("moddepth", 0.45f); set ("mix", 0.52f);
            set ("lowcut", 50.0f); set ("highcut", 8200.0f); set ("ducking", 0.2f);
            set ("damp", 0.18f); set ("width", 1.5f); set ("air", 0.35f);
            break;

        case 7:   // Epic Trailer
            set ("mode", 3.0f); set ("predelay", 95.0f); set ("decay", 42.0f); set ("size", 1.0f);
            set ("diffusion", 0.98f); set ("modrate", 0.18f); set ("moddepth", 0.7f); set ("mix", 0.68f);
            set ("lowcut", 38.0f); set ("highcut", 6200.0f); set ("ducking", 0.1f); set ("shimmer", 0.22f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.15f); set ("width", 1.85f);
            set ("air", 0.3f);
            break;

        case 8:   // Dark Ambient
            set ("mode", 3.0f); set ("predelay", 120.0f); set ("decay", 55.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.12f); set ("moddepth", 0.8f); set ("mix", 0.75f);
            set ("lowcut", 30.0f); set ("highcut", 4800.0f); set ("ducking", 0.05f); set ("shimmer", 0.35f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.12f); set ("width", 2.0f);
            set ("air", 0.2f);
            break;

        case 9:   // Vocal Plate
            set ("mode", 1.0f); set ("predelay", 22.0f); set ("decay", 3.5f); set ("size", 0.6f);
            set ("diffusion", 0.85f); set ("modrate", 1.6f); set ("moddepth", 0.2f); set ("mix", 0.35f);
            set ("lowcut", 200.0f); set ("highcut", 10000.0f); set ("ducking", 0.7f); set ("clean", 0.5f);
            set ("damp", 0.5f); set ("width", 1.0f); set ("air", 0.6f);
            break;

        case 10:  // Drum Room
            set ("mode", 0.0f); set ("predelay", 8.0f); set ("decay", 0.9f); set ("size", 0.35f);
            set ("diffusion", 0.5f); set ("modrate", 2.0f); set ("moddepth", 0.15f); set ("mix", 0.25f);
            set ("lowcut", 120.0f); set ("highcut", 12000.0f); set ("ducking", 0.8f); set ("clean", 0.6f);
            set ("damp", 0.45f); set ("width", 1.0f); set ("air", 0.55f);
            break;

        case 11:  // Airy Hall
            set ("mode", 3.0f); set ("predelay", 55.0f); set ("decay", 14.0f); set ("size", 0.85f);
            set ("diffusion", 0.88f); set ("modrate", 0.5f); set ("moddepth", 0.4f); set ("mix", 0.5f);
            set ("lowcut", 60.0f); set ("highcut", 14000.0f); set ("ducking", 0.2f); set ("shimmer", 0.1f);
            set ("damp", 0.22f); set ("width", 1.5f); set ("air", 0.85f);
            break;

        case 12:  // Frozen Cave
            set ("mode", 3.0f); set ("predelay", 140.0f); set ("decay", 48.0f); set ("size", 1.0f);
            set ("diffusion", 0.95f); set ("modrate", 0.08f); set ("moddepth", 0.9f); set ("mix", 0.7f);
            set ("lowcut", 40.0f); set ("highcut", 3800.0f); set ("shimmer", 0.45f);
            set ("damp", 0.1f); set ("width", 1.9f); set ("air", 0.1f);
            break;

        default:
            break;
    }

    updateModeButtons();
    repaint();
}

void ReverbXAudioProcessorEditor::updateModeButtons()
{
    if (auto* raw = apvts.getRawParameterValue ("mode"))
    {
        const int mode = (int) raw->load();
        if (mode == currentMode)
            return;

        currentMode = mode;
        for (int i = 0; i < 5; ++i)
            modeButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);
    }
}

void ReverbXAudioProcessorEditor::timerCallback()
{
    updateModeButtons();
    if (lowCurve != nullptr) lowCurve->repaint();
    if (highCurve != nullptr) highCurve->repaint();
    mix.slider.repaint();
    wave.repaint();
}

void ReverbXAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (ReverbXLookAndFeel::background());

    auto panel = getLocalBounds().toFloat().reduced (10.0f);
    g.setGradientFill (juce::ColourGradient (ReverbXLookAndFeel::panel().brighter (0.06f), panel.getTopLeft(),
                                             ReverbXLookAndFeel::background(), panel.getBottomRight(), false));
    g.fillRoundedRectangle (panel, 16.0f);
    g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.12f));
    g.drawRoundedRectangle (panel.reduced (0.5f), 16.0f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine (58, 26.0f, (float) getWidth() - 26.0f);

    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("DEEP CINEMATIC REVERB  \u2022  MUSART", juce::Rectangle<int> (0, 40, getWidth(), 14),
                juce::Justification::centred, false);
}

void ReverbXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (26, 14);

    // header
    auto header = area.removeFromTop (40);
    presetCaption.setBounds (header.removeFromLeft (58).withSizeKeepingCentre (58, 16));
    presetBox.setBounds (header.removeFromLeft (180).withSizeKeepingCentre (180, 26));
    bypassButton.setBounds (header.removeFromRight (96).withSizeKeepingCentre (96, 26));
    titleLabel.setBounds (header.reduced (10, 0));

    area.removeFromTop (8);

    // wave display
    wave.setBounds (area.removeFromTop (160));
    area.removeFromTop (16);

    // mode pills
    auto pillRow = area.removeFromTop (32);
    const int pillWidth = 112;
    const int pillGap = 6;
    const int totalWidth = 5 * pillWidth + 4 * pillGap;
    const int pillStartX = pillRow.getCentreX() - totalWidth / 2;
    for (int i = 0; i < 5; ++i)
        modeButtons[(size_t) i].setBounds (pillStartX + i * (pillWidth + pillGap),
                                           pillRow.getY(), pillWidth, 32);

    area.removeFromTop (22);

    // middle band: left column, centre mix knob, right column
    auto middle = area.removeFromTop (200);
    auto leftCol = middle.removeFromLeft (290);
    auto rightCol = middle.removeFromRight (290);
    auto centre = middle;

    const int rowGap = 12;
    auto placeColumn = [] (juce::Rectangle<int> column, Capsule& a, Capsule& b, Capsule& c)
    {
        const int h = kCapsuleHeight;
        a.slider.setBounds (column.removeFromTop (h));
        column.removeFromTop (rowGap);
        b.slider.setBounds (column.removeFromTop (h));
        column.removeFromTop (rowGap);
        c.slider.setBounds (column.removeFromTop (h));
    };

    placeColumn (leftCol, preDelay, decay, size);
    placeColumn (rightCol, diffusion, modRate, modDepth);

    const int knobSize = juce::jmin (centre.getWidth(), centre.getHeight() + 40) - 10;
    mix.slider.setBounds (centre.withSizeKeepingCentre (knobSize, knobSize).translated (0, -6));

    area.removeFromTop (10);

    // bottom row: low cut curve, ducking, high cut curve
    auto bottom = area.removeFromTop (86);
    if (lowCurve != nullptr)
        lowCurve->setBounds (bottom.removeFromLeft (260));
    bottom.removeFromLeft (20);
    if (highCurve != nullptr)
        highCurve->setBounds (bottom.removeFromRight (260));

    ducking.slider.setBounds (bottom.withSizeKeepingCentre (juce::jmin (280, bottom.getWidth()), kCapsuleHeight));

    area.removeFromTop (12);

    // last row: shimmer, sidechain, sc rate, clean, air, output
    auto lastRow = area.removeFromTop (kCapsuleHeight);
    const int count = 6;
    const int gap = 8;
    const int cellWidth = (lastRow.getWidth() - (count - 1) * gap) / count;

    Capsule* extras[count] = { &shimmer, &pulse, &pulseRate, &clean, &air, &output };
    for (int i = 0; i < count; ++i)
    {
        extras[i]->slider.setBounds (lastRow.getX() + i * (cellWidth + gap), lastRow.getY(),
                                     cellWidth, kCapsuleHeight);
    }
}
