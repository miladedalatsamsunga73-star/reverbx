#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>
#include <vector>

namespace
{
constexpr int kWidth = 1240;
constexpr int kHeight = 1040;
constexpr int kCapsuleHeight = 38;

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

// 3D cube vertex transform
struct Vec3 { float x, y, z; };
} // namespace

//==============================================================================
ReverbXLookAndFeel::ReverbXLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, glass());
    setColour (juce::ComboBox::outlineColourId, accent().withAlpha (0.5f));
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
    const float radius = juce::jmin (bounds.getHeight() * 0.5f, 8.0f);

    // 3D depth shadow
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 2.0f), radius);

    // background
    g.setColour (glass().brighter (0.02f));
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    auto fill = bounds.withWidth (juce::jmax (2.0f, sliderPos - bounds.getX()));
    if (fill.getWidth() > 1.0f)
    {
        g.setGradientFill (juce::ColourGradient (accent().withAlpha (0.9f), bounds.getX(), bounds.getY(),
                                                 accent2().withAlpha (0.6f), bounds.getRight(), bounds.getY(),
                                                 false));
        g.fillRoundedRectangle (fill, radius);

        // glow knob
        g.setColour (accentSoft().withAlpha (0.9f));
        g.fillEllipse (sliderPos - 6.0f, bounds.getCentreY() - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillEllipse (sliderPos - 2.5f, bounds.getCentreY() - 2.5f, 5.0f, 5.0f);
    }

    auto textArea = bounds.reduced (12.0f, 0.0f);
    g.setColour (text());
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
    g.drawText (slider.getName().toUpperCase(), textArea.toNearestInt(),
                juce::Justification::centredLeft, false);

    g.setColour (accentSoft());
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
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

    // outer glow rings
    for (int r = 0; r < 4; ++r)
    {
        const float rr = radius + 6.0f + (float) r * 8.0f + 2.0f * std::sin (t * 1.4f + (float) r);
        g.setColour (accent().withAlpha (0.08f - (float) r * 0.018f));
        g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.0f);
    }

    juce::Path circle;
    circle.addEllipse (area);

    // 3D sphere body
    g.setGradientFill (juce::ColourGradient (glass().brighter (0.2f), cx, cy - radius,
                                             panel().darker (0.7f), cx, cy + radius, false));
    g.fillPath (circle);

    {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (circle);

        const float level = juce::jlimit (0.0f, 1.0f, sliderPosProportional);
        const float top = area.getBottom() - diameter * level;

        g.setGradientFill (juce::ColourGradient (accent().brighter (0.4f), area.getCentreX(), top,
                                                 accent2().darker (0.3f), area.getCentreX(), area.getBottom(),
                                                 false));
        g.fillRect (juce::Rectangle<float> (area.getX(), top, area.getWidth(), area.getBottom() - top));

        // highlight
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.fillEllipse (area.getX() + diameter * 0.15f, area.getY() + diameter * 0.1f,
                       diameter * 0.4f, diameter * 0.25f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawEllipse (area.reduced (0.5f), 1.5f);

    g.setColour (text());
    g.setFont (juce::Font (juce::FontOptions (diameter * 0.2f, juce::Font::bold)));
    g.drawText (juce::String (juce::roundToInt (sliderPosProportional * 100.0f)) + "%",
                area.toNearestInt(), juce::Justification::centred, false);
}

void ReverbXLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                               const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    const float radius = bounds.getHeight() * 0.35f;

    // 3D shadow
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 2.5f), radius);

    if (on)
    {
        // glow
        g.setColour (accent().withAlpha (0.25f));
        g.fillRoundedRectangle (bounds.expanded (3.0f), radius + 3.0f);

        g.setGradientFill (juce::ColourGradient (accent().brighter (0.25f), bounds.getX(), bounds.getY(),
                                                 accent2().darker (0.1f), bounds.getRight(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, radius);

        g.setColour (accentSoft().withAlpha (0.9f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.2f);

        // top highlight
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.drawRoundedRectangle (bounds.reduced (1.0f).withHeight (bounds.getHeight() * 0.4f), radius, 0.8f);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (glass().brighter (0.1f), bounds.getX(), bounds.getY(),
                                                 panel().darker (0.4f), bounds.getX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, radius);

        g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.18f : 0.08f));
        g.drawRoundedRectangle (bounds, radius, 1.0f);

        // top highlight
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (bounds.reduced (1.0f).withHeight (bounds.getHeight() * 0.35f), radius, 0.6f);
    }

    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (bounds, radius);
    }
}

juce::Font ReverbXLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::FontOptions (juce::jmin (13.0f, (float) buttonHeight * 0.4f), juce::Font::bold));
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

    juce::ColourGradient glow (ReverbXLookAndFeel::accent().withAlpha (0.25f), bounds.getCentreX(),
                              bounds.getCentreY(), juce::Colours::transparentBlack, bounds.getX(),
                              bounds.getY(), true);
    g.setGradientFill (glow);
    g.fillRoundedRectangle (bounds, 14.0f);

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

    // spectrum bars at bottom
    {
        const int bars = 32;
        const float barW = bounds.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            const float h = (0.15f + 0.85f * (0.5f + 0.5f * std::sin (phase * 1.1f + (float) i * 0.55f))) * bounds.getHeight() * 0.25f * (0.4f + level * 0.6f);
            const float x = bounds.getX() + (float) i * barW;
            const float y = bounds.getBottom() - h;
            const float t = (float) i / (float) (bars - 1);
            juce::Colour c = ReverbXLookAndFeel::cyan().interpolatedWith (ReverbXLookAndFeel::magenta(), t);
            g.setColour (c.withAlpha (0.55f));
            g.fillRoundedRectangle (x + 1.0f, y, barW - 2.0f, h, 2.0f);
        }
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
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText (title, getLocalBounds().removeFromTop (16), juce::Justification::centredLeft, false);
    g.setColour (ReverbXLookAndFeel::text());
    g.drawText (formatHz (hz), getLocalBounds().removeFromTop (16), juce::Justification::centredRight, false);

    auto plot = bounds.withTrimmedTop (20.0f);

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
// Particle field (Logic Pro style note particles)
ParticleField::ParticleField (ReverbXAudioProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    wasActive.fill (false);
    startTimerHz (30);
}

void ParticleField::timerCallback()
{
    const float W = (float) getWidth();
    const float H = (float) getHeight();
    if (W < 10.0f || H < 10.0f) { repaint(); return; }

    // Spawn from MIDI note-on events (one-shot bursts, even for short taps)
    for (int i = 0; i < 128; ++i)
    {
        const int v = processor.consumeNoteOn (i);
        if (v > 0)
        {
            const float hue = (float) i / 128.0f;
            const int count = 10 + (v / 16);
            for (int k = 0; k < count; ++k)
            {
                Particle pt;
                // spawn around the note's horizontal position, lower area
                const float baseX = W * (0.08f + 0.84f * ((float) i / 127.0f));
                pt.x = baseX + (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 34.0f;
                pt.y = H * (0.72f + juce::Random::getSystemRandom().nextFloat() * 0.12f);
                // float upward with gentle sideways drift
                pt.vx = (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.9f;
                pt.vy = -0.6f - juce::Random::getSystemRandom().nextFloat() * 1.6f;
                pt.life = 1.0f;
                pt.size = 1.6f + (float) v / 50.0f + juce::Random::getSystemRandom().nextFloat() * 1.2f;
                // vivid color per note, slight variation
                const float h = hue + (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.06f;
                pt.col = juce::Colour::fromHSV (juce::jlimit (0.0f, 1.0f, h), 0.9f, 1.0f, 1.0f);
                particles.push_back (pt);
            }
            // a few larger glowing orbs
            for (int k = 0; k < 3; ++k)
            {
                Particle pt;
                const float baseX = W * (0.08f + 0.84f * ((float) i / 127.0f));
                pt.x = baseX + (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 20.0f;
                pt.y = H * (0.78f + juce::Random::getSystemRandom().nextFloat() * 0.08f);
                pt.vx = (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.5f;
                pt.vy = -0.4f - juce::Random::getSystemRandom().nextFloat() * 0.9f;
                pt.life = 1.0f;
                pt.size = 4.0f + (float) v / 30.0f;
                pt.col = juce::Colour::fromHSV (hue, 0.7f, 1.0f, 0.95f);
                particles.push_back (pt);
            }
        }
    }

    // Sustained notes keep emitting a gentle stream while held
    for (int i = 0; i < 128; ++i)
    {
        const int v = processor.getNoteVel (i);
        if (v > 0 && juce::Random::getSystemRandom().nextFloat() < 0.35f)
        {
            const float hue = (float) i / 128.0f;
            Particle pt;
            const float baseX = W * (0.08f + 0.84f * ((float) i / 127.0f));
            pt.x = baseX + (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 26.0f;
            pt.y = H * 0.78f;
            pt.vx = (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.6f;
            pt.vy = -0.5f - juce::Random::getSystemRandom().nextFloat() * 1.1f;
            pt.life = 0.9f;
            pt.size = 1.4f + (float) v / 60.0f;
            pt.col = juce::Colour::fromHSV (hue, 0.8f, 1.0f, 0.9f);
            particles.push_back (pt);
        }
    }

    // Spawn from audio tail (subtle ambient particles)
    const float lvl = processor.getTailLevel() * 4.0f;
    audioLevel += (lvl - audioLevel) * 0.15f;
    if (audioLevel > 0.3f && juce::Random::getSystemRandom().nextFloat() < 0.25f)
    {
        Particle pt;
        pt.x = juce::Random::getSystemRandom().nextFloat() * W;
        pt.y = H * (0.6f + juce::Random::getSystemRandom().nextFloat() * 0.35f);
        pt.vx = (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.6f;
        pt.vy = -0.3f - juce::Random::getSystemRandom().nextFloat() * 0.9f;
        pt.life = 0.7f;
        pt.size = 1.2f + audioLevel * 1.6f;
        const float hue = juce::Random::getSystemRandom().nextFloat();
        pt.col = juce::Colour::fromHSV (hue, 0.6f, 1.0f, 0.85f);
        particles.push_back (pt);
    }

    // Update: float upward, gentle sway, slow fade (no harsh gravity)
    for (auto& pt : particles)
    {
        pt.x += pt.vx;
        pt.y += pt.vy;
        pt.vx += (juce::Random::getSystemRandom().nextFloat() - 0.5f) * 0.02f;
        pt.vx *= 0.992f;
        pt.vy *= 0.998f;
        // gentle upward acceleration taper
        if (pt.vy > -0.15f) pt.vy -= 0.005f;
        pt.life -= 0.006f + (1.0f - pt.life) * 0.002f;
        // wrap horizontally
        if (pt.x < -10.0f) pt.x = W + 10.0f;
        if (pt.x > W + 10.0f) pt.x = -10.0f;
    }
    particles.erase (std::remove_if (particles.begin(), particles.end(),
        [] (const Particle& pt) { return pt.life <= 0.0f || pt.y < -20.0f; }), particles.end());
    if (particles.size() > 900) particles.erase (particles.begin(), particles.begin() + (particles.size() - 900));
    repaint();
}

void ParticleField::paint (juce::Graphics& g)
{
    // draw glow layer first
    for (const auto& pt : particles)
    {
        const float a = juce::jlimit (0.0f, 1.0f, pt.life);
        g.setColour (pt.col.withAlpha (a * 0.18f));
        g.fillEllipse (pt.x - pt.size * 4.0f, pt.y - pt.size * 4.0f, pt.size * 8.0f, pt.size * 8.0f);
    }
    // core dots
    for (const auto& pt : particles)
    {
        const float a = juce::jlimit (0.0f, 1.0f, pt.life);
        g.setColour (pt.col.withAlpha (a * 0.9f));
        g.fillEllipse (pt.x - pt.size, pt.y - pt.size, pt.size * 2.0f, pt.size * 2.0f);
        // bright center
        g.setColour (juce::Colours::white.withAlpha (a * 0.55f));
        g.fillEllipse (pt.x - pt.size * 0.35f, pt.y - pt.size * 0.35f, pt.size * 0.7f, pt.size * 0.7f);
    }
}

// Freq cut range (horizontal, two handles)
FreqCutRange::FreqCutRange (juce::AudioProcessorValueTreeState& a) : apvts (a)
{
    setInterceptsMouseClicks (true, true);
}

void FreqCutRange::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (4.0f);
    g.setColour (juce::Colour (0xff12152a));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    const float lc = apvts.getRawParameterValue ("lowcut")->load();
    const float hc = apvts.getRawParameterValue ("highcut")->load();
    const float lcT = juce::jlimit (0.0f, 1.0f, std::log (lc / 20.0f) / std::log (1000.0f));
    const float hcT = juce::jlimit (0.0f, 1.0f, std::log (hc / 20.0f) / std::log (1000.0f));

    const float xL = b.getX() + lcT * b.getWidth();
    const float xH = b.getX() + hcT * b.getWidth();

    // passband fill
    g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.25f));
    g.fillRoundedRectangle (juce::Rectangle<float> (xL, b.getY() + 4.0f, juce::jmax (2.0f, xH - xL), b.getHeight() - 8.0f), 6.0f);

    // handles
    g.setColour (ReverbXLookAndFeel::cyan());
    g.fillRoundedRectangle (xL - 6.0f, b.getY() + 2.0f, 12.0f, b.getHeight() - 4.0f, 4.0f);
    g.setColour (ReverbXLookAndFeel::green());
    g.fillRoundedRectangle (xH - 6.0f, b.getY() + 2.0f, 12.0f, b.getHeight() - 4.0f, 4.0f);

    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
    g.drawText ("LC", (int) xL - 12, (int) b.getY(), 24, (int) b.getHeight(), juce::Justification::centred, false);
    g.drawText ("HC", (int) xH - 12, (int) b.getY(), 24, (int) b.getHeight(), juce::Justification::centred, false);
}

void FreqCutRange::mouseDown (const juce::MouseEvent& e)
{
    auto b = getLocalBounds().toFloat().reduced (4.0f);
    const float lc = apvts.getRawParameterValue ("lowcut")->load();
    const float hc = apvts.getRawParameterValue ("highcut")->load();
    const float lcT = std::log (lc / 20.0f) / std::log (1000.0f);
    const float hcT = std::log (hc / 20.0f) / std::log (1000.0f);
    const float xL = b.getX() + lcT * b.getWidth();
    const float xH = b.getX() + hcT * b.getWidth();
    if (std::abs ((float) e.x - xL) < 12.0f) dragging = 1;
    else if (std::abs ((float) e.x - xH) < 12.0f) dragging = 2;
    else if ((float) e.x < (xL + xH) * 0.5f) dragging = 1;
    else dragging = 2;
}

void FreqCutRange::mouseDrag (const juce::MouseEvent& e)
{
    auto b = getLocalBounds().toFloat().reduced (4.0f);
    const float t = juce::jlimit (0.0f, 1.0f, ((float) e.x - b.getX()) / b.getWidth());
    const float freq = 20.0f * std::pow (1000.0f, t);
    if (dragging == 1)
    {
        if (auto* p = apvts.getParameter ("lowcut"))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (freq));
    }
    else if (dragging == 2)
    {
        if (auto* p = apvts.getParameter ("highcut"))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (freq));
    }
    repaint();
}

void FreqCutRange::mouseUp (const juce::MouseEvent&) { dragging = 0; }

// 3D Cube Mixer
CubeMixer::CubeMixer (juce::AudioProcessorValueTreeState& a) : apvts (a)
{
    setInterceptsMouseClicks (true, true);
    startTimerHz (30);
}

float CubeMixer::mixValue() const
{
    if (auto* p = apvts.getParameter ("mix"))
        return p->getValue();
    return 0.5f;
}

void CubeMixer::setMix (float v)
{
    if (auto* p = apvts.getParameter ("mix"))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

float CubeMixer::sizeValue() const
{
    if (auto* p = apvts.getParameter ("size"))
        return p->getValue();
    return 0.7f;
}

void CubeMixer::setSize (float v)
{
    if (auto* p = apvts.getParameter ("size"))
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

int CubeMixer::currentMode() const
{
    if (auto* p = apvts.getRawParameterValue ("mode"))
        return (int) p->load();
    return 3;
}

void CubeMixer::timerCallback()
{
    phase += 0.03f;
    if (phase > 6.2831853f) phase -= 6.2831853f;
    rotY += 0.008f;
    if (rotY > 6.2831853f) rotY -= 6.2831853f;
    repaint();
}

int CubeMixer::currentShape() const
{
    if (auto* p = apvts.getRawParameterValue ("geom"))
        return (int) p->load();
    return 0;
}

void CubeMixer::setShape (int v)
{
    if (auto* p = apvts.getParameter ("geom"))
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) juce::jlimit (0, 3, v)));
}

void CubeMixer::mouseDown (const juce::MouseEvent& e)
{
    dragStartY = (float) e.y;
    dragStartMix = mixValue();
    dragStartX = (float) e.x;
    dragStartSize = sizeValue();
    dragMode = 0;
    shapeDrag = false;
}

void CubeMixer::mouseDrag (const juce::MouseEvent& e)
{
    const float dx = (float) e.x - dragStartX;
    const float dy = dragStartY - (float) e.y;
    if (dragMode == 0)
    {
        if (std::abs (dx) > 6.0f || std::abs (dy) > 6.0f)
            dragMode = (std::abs (dx) > std::abs (dy)) ? 2 : 1;
    }
    if (e.mods.isShiftDown())
    {
        // shift-drag changes geometry shape (horizontal) or roundness (vertical)
        if (std::abs (dx) > 4.0f)
        {
            int s = (currentShape() + (dx > 0 ? 1 : 3)) % 4;
            setShape (s);
            dragStartX = (float) e.x;
        }
        repaint();
        return;
    }
    if (dragMode == 2)
    {
        const float newSize = juce::jlimit (0.0f, 1.0f, dragStartSize + dx / 120.0f);
        setSize (newSize);
    }
    else if (dragMode == 1)
    {
        const float newMix = juce::jlimit (0.0f, 1.0f, dragStartMix + dy / 100.0f);
        setMix (newMix);
    }
    repaint();
}

void CubeMixer::mouseUp (const juce::MouseEvent&)
{
    dragMode = 0;
    shapeDrag = false;
}

void CubeMixer::mouseDoubleClick (const juce::MouseEvent&)
{
    setShape ((currentShape() + 1) % 4);
    repaint();
}

void CubeMixer::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    if (e.mods.isShiftDown())
    {
        int s = currentShape() + (d.deltaY > 0 ? 1 : 3);
        setShape (s % 4);
    }
    else if (e.mods.isCtrlDown())
    {
        const float newSize = juce::jlimit (0.0f, 1.0f, sizeValue() + d.deltaY * 0.1f);
        setSize (newSize);
    }
    else
    {
        const float newMix = juce::jlimit (0.0f, 1.0f, mixValue() + d.deltaY * 0.1f);
        setMix (newMix);
    }
    repaint();
}

void CubeMixer::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();

    const float sizeParam = sizeValue();
    const float mixParam = mixValue();
    const int mode = currentMode();
    const int shape = currentShape();

    // Room color per mode
    juce::Colour roomCol = ReverbXLookAndFeel::accent();
    switch (mode)
    {
        case 0: roomCol = ReverbXLookAndFeel::cyan();    break;
        case 1: roomCol = ReverbXLookAndFeel::magenta(); break;
        case 2: roomCol = ReverbXLookAndFeel::amber();   break;
        case 3: roomCol = ReverbXLookAndFeel::violet();  break;
        case 4: roomCol = ReverbXLookAndFeel::green();   break;
        default: break;
    }

    // Aspect ratios per mode (room proportions)
    float sx = 1.0f, sy = 1.0f, sz = 1.0f;
    switch (mode)
    {
        case 0: sx = 1.0f;  sy = 0.85f; sz = 1.0f;  break;
        case 1: sx = 1.5f;  sy = 0.32f; sz = 1.3f;  break;
        case 2: sx = 1.3f;  sy = 0.38f; sz = 1.5f;  break;
        case 3: sx = 0.9f;  sy = 1.55f; sz = 1.1f;  break;
        case 4: sx = 1.0f;  sy = 1.0f;  sz = 1.0f;  break;
        default: break;
    }

    const float baseSize = juce::jmin (bounds.getWidth(), bounds.getHeight()) * (0.42f + 0.42f * sizeParam);
    const float half = baseSize * 0.5f;

    // floor shadow
    {
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.45f), cx, cy + half * 1.2f,
                                juce::Colours::transparentBlack, cx, cy + half * 1.2f + 6.0f, true);
        g.setGradientFill (sh);
        g.fillEllipse (cx - baseSize * 0.7f, cy + half * 0.9f, baseSize * 1.4f, baseSize * 0.35f);
    }

    // Rotation
    const float ax = 0.38f + 0.12f * std::sin (phase * 0.5f);
    const float ay = rotY;
    const float cosX = std::cos (ax), sinX = std::sin (ax);
    const float cosY = std::cos (ay), sinY = std::sin (ay);

    auto rotate = [&] (float x, float y, float z, float& zx, float& zy) -> juce::Point<float>
    {
        float y1 = y * cosX - z * sinX;
        float z1 = y * sinX + z * cosX;
        float x2 = x * cosY + z1 * sinY;
        float z2 = -x * sinY + z1 * cosY;
        zx = z2; zy = y1;
        const float persp = 3.0f;
        const float scale = persp / (persp + z2 * 0.004f);
        return juce::Point<float> (cx + x2 * scale, cy + y1 * scale);
    };

    const float liquidLevel = mixParam;
    const float t = phase;

    // Light direction (for per-face shading)
    const float lx = 0.4f, ly = -0.6f, lz = 0.7f;

    if (shape == 0) // Cube
    {
        const float v[8][3] = {
            {-half * sx, -half * sy, -half * sz}, {half * sx, -half * sy, -half * sz},
            {half * sx,  half * sy, -half * sz}, {-half * sx,  half * sy, -half * sz},
            {-half * sx, -half * sy,  half * sz}, {half * sx, -half * sy,  half * sz},
            {half * sx,  half * sy,  half * sz}, {-half * sx,  half * sy,  half * sz}
        };

        juce::Point<float> pp[8];
        float zz[8];
        for (int i = 0; i < 8; ++i)
        {
            float zx, zy;
            pp[i] = rotate (v[i][0], v[i][1], v[i][2], zx, zy);
            zz[i] = zx;
        }

        const int faces[6][4] = {
            {0, 1, 2, 3}, {4, 5, 6, 7},
            {0, 4, 7, 3}, {1, 5, 6, 2},
            {0, 1, 5, 4}, {3, 2, 6, 7}
        };
        // face normals
        const float fn[6][3] = {
            {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0}, {0,-1,0}, {0,1,0}
        };

        float depths[6];
        for (int f = 0; f < 6; ++f)
        {
            float z = 0;
            for (int i = 0; i < 4; ++i) z += zz[faces[f][i]];
            depths[f] = z / 4.0f;
        }
        int order[6] = {0,1,2,3,4,5};
        std::sort (order, order + 6, [&] (int a, int b) { return depths[a] > depths[b]; });

        for (int fi = 0; fi < 6; ++fi)
        {
            int f = order[fi];
            juce::Path facePath;
            facePath.startNewSubPath (pp[faces[f][0]]);
            for (int i = 1; i < 4; ++i) facePath.lineTo (pp[faces[f][i]]);
            facePath.closeSubPath();

            // shading
            float dot = fn[f][0]*lx + fn[f][1]*ly + fn[f][2]*lz;
            // rotate normal by Y then X approx (use original; good enough)
            float nd = juce::jlimit (0.0f, 1.0f, 0.35f + 0.65f * (dot * 0.5f + 0.5f));

            const bool isFront = (depths[f] > 0.5f * (depths[0]+depths[5])); // approximate front
            // Determine front face: the one with largest +z depth? We'll mark the face facing camera as the one with max avg transformed z? Actually front = largest z (closest). We'll just fill liquid on the face whose normal points toward camera most.

            // Simple: fill all faces with panel color modulated by shading; front face gets liquid.
            juce::Colour base = ReverbXLookAndFeel::panel().brighter (0.05f + nd * 0.15f);
            g.setColour (base.withAlpha (0.85f));
            g.fillPath (facePath);

            // front face detection: face with highest average z (closest to camera) among sorted last
            bool frontFace = (fi == 5);
            if (frontFace)
            {
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (facePath);
                auto fb = facePath.getBounds();
                const float liqTop = fb.getBottom() - fb.getHeight() * liquidLevel;
                juce::Path liq;
                liq.startNewSubPath (fb.getX(), fb.getBottom());
                const int steps = 24;
                for (int i = 0; i <= steps; ++i)
                {
                    const float tt = (float) i / (float) steps;
                    const float x = fb.getX() + tt * fb.getWidth();
                    const float wave = std::sin (tt * 6.2831853f * 2.0f + t) * 3.5f
                                     + std::sin (tt * 6.2831853f * 3.7f + t * 1.3f) * 1.8f;
                    liq.lineTo (x, liqTop + wave);
                }
                liq.lineTo (fb.getRight(), fb.getBottom());
                liq.closeSubPath();
                g.setGradientFill (juce::ColourGradient (roomCol.brighter (0.5f).withAlpha (0.95f), fb.getCentreX(), liqTop,
                                                         roomCol.withAlpha (0.6f), fb.getCentreX(), fb.getBottom(), false));
                g.fillPath (liq);
                // bubbles
                for (int i = 0; i < 10; ++i)
                {
                    const float a = t * 0.7f + (float) i * 0.45f;
                    const float bx = fb.getCentreX() + std::sin (a * 1.3f) * fb.getWidth() * 0.32f;
                    const float by = liqTop + 4.0f + std::fmod (t * 22.0f + (float) i * 13.0f, fb.getHeight() * liquidLevel + 4.0f);
                    const float br = 1.4f + 1.4f * (0.5f + 0.5f * std::sin (a));
                    g.setColour (roomCol.brighter (0.6f).withAlpha (0.7f));
                    g.fillEllipse (bx - br, by - br, br * 2.0f, br * 2.0f);
                }
                // surface
                juce::Path surf;
                for (int i = 0; i <= steps; ++i)
                {
                    const float tt = (float) i / (float) steps;
                    const float x = fb.getX() + tt * fb.getWidth();
                    const float wave = std::sin (tt * 6.2831853f * 2.0f + t) * 3.5f
                                     + std::sin (tt * 6.2831853f * 3.7f + t * 1.3f) * 1.8f;
                    if (i == 0) surf.startNewSubPath (x, liqTop + wave);
                    else surf.lineTo (x, liqTop + wave);
                }
                g.setColour (roomCol.brighter (0.7f).withAlpha (0.95f));
                g.strokePath (surf, juce::PathStrokeType (1.6f));
            }

            g.setColour (roomCol.withAlpha (0.25f + nd * 0.25f));
            g.strokePath (facePath, juce::PathStrokeType (1.0f));
        }

        const int edges[12][2] = {
            {0,1},{1,2},{2,3},{3,0},
            {4,5},{5,6},{6,7},{7,4},
            {0,4},{1,5},{2,6},{3,7}
        };
        // edges with glow (thicker halo for a more luxurious look)
        for (int e = 0; e < 12; ++e)
        {
            g.setColour (roomCol.brighter (0.7f).withAlpha (0.22f));
            g.drawLine (pp[edges[e][0]].x, pp[edges[e][0]].y,
                       pp[edges[e][1]].x, pp[edges[e][1]].y, 3.6f);
            g.setColour (roomCol.brighter (0.9f).withAlpha (0.75f));
            g.drawLine (pp[edges[e][0]].x, pp[edges[e][0]].y,
                       pp[edges[e][1]].x, pp[edges[e][1]].y, 1.5f);
        }

        // rim glow
        {
            juce::ColourGradient rim (roomCol.withAlpha (0.18f), cx, cy,
                                     juce::Colours::transparentBlack, cx, cy, true);
            // draw as ellipse around
        }
    }
    else if (shape == 1) // Cylinder
    {
        const float r = half * sx;
        const float h = half * sy * 2.0f;
        // top and bottom ellipses
        juce::Path top, bottom;
        const int segs = 32;
        std::vector<juce::Point<float>> topPts, botPts;
        for (int i = 0; i <= segs; ++i)
        {
            float a = (float) i / (float) segs * 6.2831853f;
            float x = r * std::cos (a);
            float z = r * std::sin (a);
            float zx, zy;
            auto pt = rotate (x, -h * 0.5f, z, zx, zy);
            topPts.push_back (pt);
            auto pt2 = rotate (x, h * 0.5f, z, zx, zy);
            botPts.push_back (pt2);
        }
        // sort by depth not needed for simple cylinder; draw back half first
        // Back side
        {
            juce::Path side;
            for (int i = 0; i <= segs; ++i)
            {
                if (i == 0) side.startNewSubPath (topPts[i]);
                else side.lineTo (topPts[i]);
            }
            for (int i = segs; i >= 0; --i) side.lineTo (botPts[i]);
            side.closeSubPath();
            g.setColour (ReverbXLookAndFeel::panel().withAlpha (0.7f));
            g.fillPath (side);
            g.setColour (roomCol.withAlpha (0.2f));
            g.strokePath (side, juce::PathStrokeType (0.8f));
        }
        // liquid inside: vertical band
        {
            juce::Rectangle<float> fb (cx - r, cy - h * 0.5f, r * 2.0f, h);
            // approximate front face as rectangle
            g.setColour (roomCol.withAlpha (0.3f));
        }
        // Top ellipse
        {
            juce::Path el;
            el.startNewSubPath (topPts[0]);
            for (size_t i = 1; i < topPts.size(); ++i) el.lineTo (topPts[i]);
            el.closeSubPath();
            g.setColour (ReverbXLookAndFeel::panel().brighter (0.1f).withAlpha (0.8f));
            g.fillPath (el);
            g.setColour (roomCol.withAlpha (0.4f));
            g.strokePath (el, juce::PathStrokeType (1.0f));
        }
        // Bottom ellipse
        {
            juce::Path el;
            el.startNewSubPath (botPts[0]);
            for (size_t i = 1; i < botPts.size(); ++i) el.lineTo (botPts[i]);
            el.closeSubPath();
            g.setColour (ReverbXLookAndFeel::panel().darker (0.2f).withAlpha (0.8f));
            g.fillPath (el);
            g.setColour (roomCol.withAlpha (0.3f));
            g.strokePath (el, juce::PathStrokeType (1.0f));
        }
    }
    else if (shape == 2) // Sphere
    {
        const float r = half * sx;
        // outer sphere with gradient
        {
            juce::ColourGradient sph (roomCol.brighter (0.4f), cx - r * 0.3f, cy - r * 0.4f,
                                     roomCol.darker (0.5f), cx + r * 0.4f, cy + r * 0.6f, false);
            g.setGradientFill (sph);
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        // liquid band inside (horizontal)
        {
            float liqTop = cy + r - 2.0f * r * liquidLevel;
            juce::ColourGradient liq (roomCol.brighter (0.6f).withAlpha (0.7f), cx, liqTop,
                                     roomCol.withAlpha (0.4f), cx, cy + r, false);
            g.setGradientFill (liq);
            // clip to circle
            juce::Path circle; circle.addEllipse (cx - r, cy - r, r*2.0f, r*2.0f);
            juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (circle);
            g.fillRect (cx - r, liqTop, r * 2.0f, cy + r - liqTop);
        }
        // rim
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 1.5f);
        g.setColour (roomCol.withAlpha (0.35f));
        g.drawEllipse (cx - r - 2.0f, cy - r - 2.0f, r * 2.0f + 4.0f, r * 2.0f + 4.0f, 1.0f);
    }
    else // Room (wide box) - shape 3
    {
        // reuse cube but wider aspect
        sx = 1.3f; sy = 0.7f; sz = 1.1f;
        const float v[8][3] = {
            {-half * sx, -half * sy, -half * sz}, {half * sx, -half * sy, -half * sz},
            {half * sx,  half * sy, -half * sz}, {-half * sx,  half * sy, -half * sz},
            {-half * sx, -half * sy,  half * sz}, {half * sx, -half * sy,  half * sz},
            {half * sx,  half * sy,  half * sz}, {-half * sx,  half * sy,  half * sz}
        };
        juce::Point<float> pp[8];
        float zz[8];
        for (int i = 0; i < 8; ++i)
        {
            float zx, zy;
            pp[i] = rotate (v[i][0], v[i][1], v[i][2], zx, zy);
            zz[i] = zx;
        }
        const int faces[6][4] = {
            {0, 1, 2, 3}, {4, 5, 6, 7},
            {0, 4, 7, 3}, {1, 5, 6, 2},
            {0, 1, 5, 4}, {3, 2, 6, 7}
        };
        float depths[6];
        for (int f = 0; f < 6; ++f)
        {
            float z = 0;
            for (int i = 0; i < 4; ++i) z += zz[faces[f][i]];
            depths[f] = z / 4.0f;
        }
        int order[6] = {0,1,2,3,4,5};
        std::sort (order, order + 6, [&] (int a, int b) { return depths[a] > depths[b]; });
        for (int fi = 0; fi < 6; ++fi)
        {
            int f = order[fi];
            juce::Path facePath;
            facePath.startNewSubPath (pp[faces[f][0]]);
            for (int i = 1; i < 4; ++i) facePath.lineTo (pp[faces[f][i]]);
            facePath.closeSubPath();
            bool front = (fi == 5);
            if (front)
            {
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (facePath);
                auto fb = facePath.getBounds();
                const float liqTop = fb.getBottom() - fb.getHeight() * liquidLevel;
                juce::Path liq;
                liq.startNewSubPath (fb.getX(), fb.getBottom());
                const int steps = 24;
                for (int i = 0; i <= steps; ++i)
                {
                    const float tt = (float) i / (float) steps;
                    const float x = fb.getX() + tt * fb.getWidth();
                    const float wave = std::sin (tt * 6.2831853f * 2.0f + t) * 3.5f
                                     + std::sin (tt * 6.2831853f * 3.7f + t * 1.3f) * 1.8f;
                    liq.lineTo (x, liqTop + wave);
                }
                liq.lineTo (fb.getRight(), fb.getBottom());
                liq.closeSubPath();
                g.setGradientFill (juce::ColourGradient (roomCol.brighter (0.5f).withAlpha (0.95f), fb.getCentreX(), liqTop,
                                                         roomCol.withAlpha (0.6f), fb.getCentreX(), fb.getBottom(), false));
                g.fillPath (liq);
                juce::Path surf;
                for (int i = 0; i <= 24; ++i)
                {
                    const float tt = (float) i / 24.0f;
                    const float x = fb.getX() + tt * fb.getWidth();
                    const float wave = std::sin (tt * 6.2831853f * 2.0f + t) * 3.5f
                                     + std::sin (tt * 6.2831853f * 3.7f + t * 1.3f) * 1.8f;
                    if (i == 0) surf.startNewSubPath (x, liqTop + wave);
                    else surf.lineTo (x, liqTop + wave);
                }
                g.setColour (roomCol.brighter (0.7f).withAlpha (0.95f));
                g.strokePath (surf, juce::PathStrokeType (1.6f));
            }
            g.setColour (front ? ReverbXLookAndFeel::panel().brighter (0.1f).withAlpha (0.85f)
                               : ReverbXLookAndFeel::panel().withAlpha (0.6f));
            g.fillPath (facePath);
            g.setColour (roomCol.withAlpha (front ? 0.5f : 0.2f));
            g.strokePath (facePath, juce::PathStrokeType (front ? 1.2f : 0.8f));
        }
        const int edges[12][2] = {
            {0,1},{1,2},{2,3},{3,0},
            {4,5},{5,6},{6,7},{7,4},
            {0,4},{1,5},{2,6},{3,7}
        };
        for (int e = 0; e < 12; ++e)
        {
            g.setColour (roomCol.brighter (0.4f).withAlpha (0.5f));
            g.drawLine (pp[edges[e][0]].x, pp[edges[e][0]].y,
                       pp[edges[e][1]].x, pp[edges[e][1]].y, 1.0f);
        }
    }

    // Rim glow (all shapes)
    {
        g.setColour (roomCol.withAlpha (0.12f));
        g.drawRoundedRectangle (bounds.reduced (4.0f), 12.0f, 8.0f);
    }

    // Labels
    const char* shapeNames[4] = { "CUBE", "CYLINDER", "SPHERE", "ROOM" };
    g.setColour (ReverbXLookAndFeel::text());
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (shapeNames[juce::jlimit (0,3,shape)], bounds.toNearestInt().removeFromTop (18),
                juce::Justification::centredTop, false);

    g.setColour (roomCol.brighter (0.3f));
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText (juce::String (juce::roundToInt (mixParam * 100.0f)) + "%",
                bounds.toNearestInt().translated (0, 4), juce::Justification::centred, false);

    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
    g.drawText ("size " + juce::String (juce::roundToInt (sizeParam * 100.0f)) + "%   |   drag H/V, shift=shape, dbl-click",
                bounds.toNearestInt().removeFromBottom (12), juce::Justification::centred, false);
}

//==============================================================================
EQDisplay::EQDisplay (juce::AudioProcessorValueTreeState& a) : apvts (a)
{
    setInterceptsMouseClicks (true, true);
    startTimerHz (20);
}

void EQDisplay::timerCallback()
{
    phase += 0.05f;
    if (phase > 6.2831853f) phase -= 6.2831853f;
    repaint();
}

float EQDisplay::xToFreq (float x) const
{
    auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
    const float t = juce::jlimit (0.0f, 1.0f, (x - b.getX()) / b.getWidth());
    return 20.0f * std::pow (1000.0f, t);
}

float EQDisplay::yToGain (float y) const
{
    auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
    const float t = juce::jlimit (0.0f, 1.0f, (b.getBottom() - y) / b.getHeight());
    return -12.0f + t * 24.0f;
}

float EQDisplay::freqToX (float freq) const
{
    auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
    const float t = std::log (freq / 20.0f) / std::log (1000.0f);
    return b.getX() + juce::jlimit (0.0f, 1.0f, t) * b.getWidth();
}

float EQDisplay::gainToY (float gain) const
{
    auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
    const float t = (gain + 12.0f) / 24.0f;
    return b.getBottom() - juce::jlimit (0.0f, 1.0f, t) * b.getHeight();
}

void EQDisplay::nodePosition (int node, float& x, float& y) const
{
    if (node == 0)
    {
        x = freqToX (apvts.getRawParameterValue ("eqlfreq")->load());
        y = gainToY (apvts.getRawParameterValue ("eqlgain")->load());
    }
    else if (node == 1)
    {
        x = freqToX (apvts.getRawParameterValue ("eqm1freq")->load());
        y = gainToY (apvts.getRawParameterValue ("eqm1gain")->load());
    }
    else if (node == 2)
    {
        x = freqToX (apvts.getRawParameterValue ("eqm2freq")->load());
        y = gainToY (apvts.getRawParameterValue ("eqm2gain")->load());
    }
    else
    {
        x = freqToX (apvts.getRawParameterValue ("eqhfreq")->load());
        y = gainToY (apvts.getRawParameterValue ("eqhgain")->load());
    }
}

int EQDisplay::hitNode (float x, float y) const
{
    for (int i = 0; i < 4; ++i)
    {
        float nx, ny;
        nodePosition (i, nx, ny);
        if (std::hypot (x - nx, y - ny) < 14.0f)
            return i;
    }
    return -1;
}

void EQDisplay::mouseDown (const juce::MouseEvent& e)
{
    // Check cut faders first
    if (leftFaderBounds().contains ((float) e.x, (float) e.y))
    {
        draggingCut = 1;
        return;
    }
    if (rightFaderBounds().contains ((float) e.x, (float) e.y))
    {
        draggingCut = 2;
        return;
    }
    draggingNode = hitNode ((float) e.x, (float) e.y);
}

void EQDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingCut == 1)
    {
        auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
        // lowcut: 20..800 Hz, log scale; drag vertical (up = higher freq)
        const float t = juce::jlimit (0.0f, 1.0f, (b.getBottom() - (float) e.y) / b.getHeight());
        const float hz = 20.0f * std::pow (40.0f, t); // 20..800
        if (auto* p = apvts.getParameter ("lowcut"))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (hz));
        repaint();
        return;
    }
    if (draggingCut == 2)
    {
        auto b = getLocalBounds().toFloat().reduced (24.0f, 26.0f);
        const float t = juce::jlimit (0.0f, 1.0f, (b.getBottom() - (float) e.y) / b.getHeight());
        const float hz = 1000.0f * std::pow (20.0f, t); // 1000..20000
        if (auto* p = apvts.getParameter ("highcut"))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (hz));
        repaint();
        return;
    }

    if (draggingNode < 0) return;

    const float freq = xToFreq ((float) e.x);
    const float gain = yToGain ((float) e.y);

    auto setParam = [&] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
    };

    if (draggingNode == 0)
    {
        setParam ("eqlfreq", freq);
        setParam ("eqlgain", gain);
    }
    else if (draggingNode == 1)
    {
        setParam ("eqm1freq", freq);
        setParam ("eqm1gain", gain);
    }
    else if (draggingNode == 2)
    {
        setParam ("eqm2freq", freq);
        setParam ("eqm2gain", gain);
    }
    else
    {
        setParam ("eqhfreq", freq);
        setParam ("eqhgain", gain);
    }
    repaint();
}

void EQDisplay::mouseUp (const juce::MouseEvent&)
{
    draggingNode = -1;
    draggingCut = 0;
}

void EQDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    int node = hitNode ((float) e.x, (float) e.y);
    if (node < 0) return;

    // Reset the node to flat
    auto setParam = [&] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
    };

    if (node == 0) { setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f); }
    else if (node == 1) { setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f); }
    else if (node == 2) { setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 0.0f); setParam ("eqm2q", 1.0f); }
    else { setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f); }
    repaint();
}

void EQDisplay::applyPreset (int index)
{
    auto setParam = [&] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
    };

    switch (index)
    {
        case 0: // Flat
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 0.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f);
            break;
        case 1: // Vocal Presence
            setParam ("eqlfreq", 120.0f); setParam ("eqlgain", -3.0f);
            setParam ("eqm1freq", 300.0f); setParam ("eqm1gain", 2.0f); setParam ("eqm1q", 1.2f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 4.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 10000.0f); setParam ("eqhgain", 3.0f);
            break;
        case 2: // Bass Boost
            setParam ("eqlfreq", 80.0f); setParam ("eqlgain", 5.0f);
            setParam ("eqm1freq", 250.0f); setParam ("eqm1gain", 2.0f); setParam ("eqm1q", 0.8f);
            setParam ("eqm2freq", 1000.0f); setParam ("eqm2gain", -1.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -2.0f);
            break;
        case 3: // Treble Air
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -2.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 4000.0f); setParam ("eqm2gain", 3.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 12000.0f); setParam ("eqhgain", 6.0f);
            break;
        case 4: // Scoop Mids
            setParam ("eqlfreq", 150.0f); setParam ("eqlgain", 2.0f);
            setParam ("eqm1freq", 500.0f); setParam ("eqm1gain", -4.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 2000.0f); setParam ("eqm2gain", -3.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 2.0f);
            break;
        case 5: // Mastering
            setParam ("eqlfreq", 60.0f); setParam ("eqlgain", 1.0f);
            setParam ("eqm1freq", 400.0f); setParam ("eqm1gain", 0.5f); setParam ("eqm1q", 0.7f);
            setParam ("eqm2freq", 2500.0f); setParam ("eqm2gain", 1.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 10000.0f); setParam ("eqhgain", 2.0f);
            break;
        case 6: // Dark / Warm
            setParam ("eqlfreq", 100.0f); setParam ("eqlgain", 3.0f);
            setParam ("eqm1freq", 600.0f); setParam ("eqm1gain", 1.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 1500.0f); setParam ("eqm2gain", -2.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 6000.0f); setParam ("eqhgain", -5.0f);
            break;
        case 7: // Bright
            setParam ("eqlfreq", 180.0f); setParam ("eqlgain", -1.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", 5.0f);
            break;
        case 8: // Low Cut 100
            setParam ("lowcut", 100.0f);
            setParam ("eqlfreq", 100.0f); setParam ("eqlgain", -6.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 0.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f);
            break;
        case 9: // High Cut 8k
            setParam ("highcut", 8000.0f);
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 0.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -8.0f);
            break;
        case 10: // Band Pass
            setParam ("lowcut", 300.0f); setParam ("highcut", 5000.0f);
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -8.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 3.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 3.0f); setParam ("eqm2q", 2.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -8.0f);
            break;
        case 11: // Notch Mids
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 700.0f); setParam ("eqm1gain", -8.0f); setParam ("eqm1q", 4.0f);
            setParam ("eqm2freq", 2500.0f); setParam ("eqm2gain", -6.0f); setParam ("eqm2q", 3.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f);
            break;
        case 12: // Presence Boost
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -1.0f);
            setParam ("eqm1freq", 3000.0f); setParam ("eqm1gain", 4.0f); setParam ("eqm1q", 1.5f);
            setParam ("eqm2freq", 5000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 10000.0f); setParam ("eqhgain", 3.0f);
            break;
        case 13: // Warmth
            setParam ("eqlfreq", 120.0f); setParam ("eqlgain", 4.0f);
            setParam ("eqm1freq", 400.0f); setParam ("eqm1gain", 2.0f); setParam ("eqm1q", 0.8f);
            setParam ("eqm2freq", 1500.0f); setParam ("eqm2gain", 1.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 6000.0f); setParam ("eqhgain", -3.0f);
            break;
        case 14: // Airy Top
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -2.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 4000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 12000.0f); setParam ("eqhgain", 6.0f);
            break;
        case 15: // Deep Bass
            setParam ("eqlfreq", 60.0f); setParam ("eqlgain", 6.0f);
            setParam ("eqm1freq", 250.0f); setParam ("eqm1gain", 3.0f); setParam ("eqm1q", 0.7f);
            setParam ("eqm2freq", 1000.0f); setParam ("eqm2gain", -1.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -2.0f);
            break;
        case 16: // Vocal Cut
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", -6.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", -4.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f);
            break;
        case 17: // De-Ess
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 0.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 6000.0f); setParam ("eqm2gain", -5.0f); setParam ("eqm2q", 3.0f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", -4.0f);
            break;
        case 18: // Tilt Bright
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -4.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", -1.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", 5.0f);
            break;
        case 19: // Tilt Dark
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 4.0f);
            setParam ("eqm1freq", 800.0f); setParam ("eqm1gain", 1.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", -2.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", -5.0f);
            break;
        case 20: // Radio Voice
            setParam ("lowcut", 300.0f); setParam ("highcut", 3500.0f);
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -4.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 4.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 3500.0f); setParam ("eqhgain", -6.0f);
            break;
        case 21: // Telephone
            setParam ("lowcut", 500.0f); setParam ("highcut", 2500.0f);
            setParam ("eqlfreq", 400.0f); setParam ("eqlgain", -8.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 3.0f); setParam ("eqm1q", 1.5f);
            setParam ("eqm2freq", 2000.0f); setParam ("eqm2gain", 2.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 2500.0f); setParam ("eqhgain", -8.0f);
            break;
        case 22: // Mud Cut
            setParam ("eqlfreq", 250.0f); setParam ("eqlgain", -2.0f);
            setParam ("eqm1freq", 400.0f); setParam ("eqm1gain", -5.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 800.0f); setParam ("eqm2gain", -3.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", 0.0f);
            break;
        case 23: // Harsh Tame
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", 0.0f);
            setParam ("eqm1freq", 2500.0f); setParam ("eqm1gain", -3.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 5000.0f); setParam ("eqm2gain", -5.0f); setParam ("eqm2q", 3.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -4.0f);
            break;
        case 24: // Sub Boost
            setParam ("eqlfreq", 60.0f); setParam ("eqlgain", 6.0f);
            setParam ("eqm1freq", 120.0f); setParam ("eqm1gain", 3.0f); setParam ("eqm1q", 0.7f);
            setParam ("eqm2freq", 800.0f); setParam ("eqm2gain", -1.0f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 8000.0f); setParam ("eqhgain", -2.0f);
            break;
        case 25: // Crystalline
            setParam ("eqlfreq", 200.0f); setParam ("eqlgain", -2.0f);
            setParam ("eqm1freq", 1000.0f); setParam ("eqm1gain", 1.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 4000.0f); setParam ("eqm2gain", 3.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 12000.0f); setParam ("eqhgain", 6.0f);
            break;
        case 26: // Lo-Fi
            setParam ("lowcut", 250.0f); setParam ("highcut", 4000.0f);
            setParam ("eqlfreq", 300.0f); setParam ("eqlgain", -5.0f);
            setParam ("eqm1freq", 900.0f); setParam ("eqm1gain", 3.0f); setParam ("eqm1q", 2.0f);
            setParam ("eqm2freq", 2000.0f); setParam ("eqm2gain", -4.0f); setParam ("eqm2q", 1.5f);
            setParam ("eqhfreq", 4000.0f); setParam ("eqhgain", -8.0f);
            break;
        case 27: // Podcast
            setParam ("lowcut", 80.0f); setParam ("highcut", 12000.0f);
            setParam ("eqlfreq", 120.0f); setParam ("eqlgain", -3.0f);
            setParam ("eqm1freq", 200.0f); setParam ("eqm1gain", 2.0f); setParam ("eqm1q", 0.8f);
            setParam ("eqm2freq", 3000.0f); setParam ("eqm2gain", 3.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", 2.0f);
            break;
        case 28: // Drum Polish
            setParam ("eqlfreq", 80.0f); setParam ("eqlgain", 2.0f);
            setParam ("eqm1freq", 250.0f); setParam ("eqm1gain", -2.0f); setParam ("eqm1q", 1.0f);
            setParam ("eqm2freq", 4000.0f); setParam ("eqm2gain", 3.0f); setParam ("eqm2q", 1.2f);
            setParam ("eqhfreq", 9000.0f); setParam ("eqhgain", 4.0f);
            break;
        case 29: // Master Glue
            setParam ("eqlfreq", 60.0f); setParam ("eqlgain", 1.0f);
            setParam ("eqm1freq", 400.0f); setParam ("eqm1gain", 0.5f); setParam ("eqm1q", 0.7f);
            setParam ("eqm2freq", 2500.0f); setParam ("eqm2gain", 0.5f); setParam ("eqm2q", 1.0f);
            setParam ("eqhfreq", 10000.0f); setParam ("eqhgain", 1.5f);
            break;
        default:
            break;
    }
    repaint();
}

juce::Rectangle<float> EQDisplay::leftFaderBounds() const
{
    auto b = getLocalBounds().toFloat();
    return juce::Rectangle<float> (b.getX() + 2.0f, b.getY() + 26.0f, 16.0f, b.getHeight() - 30.0f);
}

juce::Rectangle<float> EQDisplay::rightFaderBounds() const
{
    auto b = getLocalBounds().toFloat();
    return juce::Rectangle<float> (b.getRight() - 18.0f, b.getY() + 26.0f, 16.0f, b.getHeight() - 30.0f);
}

void EQDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (ReverbXLookAndFeel::glass().brighter (0.03f));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    auto plot = bounds.reduced (24.0f, 26.0f);

    // Grid
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 1; i < 4; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 4.0f;
        g.drawHorizontalLine ((int) y, (int) plot.getX(), (int) plot.getRight());
    }
    for (int i = 1; i < 6; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 6.0f;
        g.drawVerticalLine ((int) x, (int) plot.getY(), (int) plot.getBottom());
    }

    // Frequency labels
    g.setColour (ReverbXLookAndFeel::dimText().withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (8.0f)));
    const float freqs[] = { 20.0f, 100.0f, 500.0f, 1000.0f, 5000.0f, 10000.0f, 20000.0f };
    for (float f : freqs)
    {
        float x = freqToX (f);
        juce::String label;
        if (f >= 1000.0f) label = juce::String (f / 1000.0f, (f < 10000 ? 1 : 0)) + "k";
        else label = juce::String ((int) f);
        g.drawText (label, (int) x - 12, (int) plot.getBottom() + 2, 24, 12,
                    juce::Justification::centred, false);
    }

    // 0 dB line
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawHorizontalLine ((int) gainToY (0.0f), (int) plot.getX(), (int) plot.getRight());

    // Gain labels
    g.setColour (ReverbXLookAndFeel::dimText().withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (8.0f)));
    for (int db = -12; db <= 12; db += 6)
    {
        if (db == 0) continue;
        float y = gainToY ((float) db);
        g.drawText (juce::String (db) + " dB", (int) plot.getX() - 42, (int) y - 6, 38, 12,
                    juce::Justification::centredRight, false);
    }

    // Magnitude curve
    juce::Path curve;
    const int steps = 120;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float freq = 20.0f * std::pow (1000.0f, t);
        const float x = plot.getX() + t * plot.getWidth();

        // Compute combined magnitude from all bands
        float gainDb = 0.0f;
        // Low shelf contribution
        {
            float fc = apvts.getRawParameterValue ("eqlfreq")->load();
            float gDb = apvts.getRawParameterValue ("eqlgain")->load();
            // Simple shelf approximation
            float ratio = freq / fc;
            float shelfGain = gDb / (1.0f + ratio * ratio * 0.5f);
            gainDb += shelfGain;
        }
        // Mid1 peak
        {
            float fc = apvts.getRawParameterValue ("eqm1freq")->load();
            float gDb = apvts.getRawParameterValue ("eqm1gain")->load();
            float q = apvts.getRawParameterValue ("eqm1q")->load();
            float df = std::log (freq / juce::jmax (20.0f, fc)) / std::log (2.0f);
            float bw = 1.0f / juce::jmax (0.3f, q);
            float w = std::exp (-0.5f * (df / bw) * (df / bw));
            gainDb += gDb * w;
        }
        // Mid2 peak
        {
            float fc = apvts.getRawParameterValue ("eqm2freq")->load();
            float gDb = apvts.getRawParameterValue ("eqm2gain")->load();
            float q = apvts.getRawParameterValue ("eqm2q")->load();
            float df = std::log (freq / juce::jmax (20.0f, fc)) / std::log (2.0f);
            float bw = 1.0f / juce::jmax (0.3f, q);
            float w = std::exp (-0.5f * (df / bw) * (df / bw));
            gainDb += gDb * w;
        }
        // High shelf
        {
            float fc = apvts.getRawParameterValue ("eqhfreq")->load();
            float gDb = apvts.getRawParameterValue ("eqhgain")->load();
            float ratio = fc / freq;
            float shelfGain = gDb / (1.0f + ratio * ratio * 0.5f);
            gainDb += shelfGain;
        }

        // Apply low-cut (highpass) and high-cut (lowpass) from the cut faders
        {
            const float lc = apvts.getRawParameterValue ("lowcut")->load();
            const float hc = apvts.getRawParameterValue ("highcut")->load();
            // highpass contribution (lowcut removes lows)
            const float hp = (freq * freq) / (freq * freq + lc * lc);
            // lowpass contribution (highcut removes highs)
            const float lp = (hc * hc) / (freq * freq + hc * hc);
            const float filtDb = 20.0f * std::log10 (juce::jmax (1e-6f, hp * lp));
            gainDb += filtDb;
        }

        const float y = gainToY (juce::jlimit (-12.0f, 12.0f, gainDb));
        if (i == 0) curve.startNewSubPath (x, y);
        else curve.lineTo (x, y);
    }

    // Fill under curve
    {
        juce::Path fill = curve;
        fill.lineTo (plot.getRight(), gainToY (0.0f));
        fill.lineTo (plot.getX(), gainToY (0.0f));
        fill.closeSubPath();
        g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.08f));
        g.fillPath (fill);
    }

    g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.9f));
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    // Nodes
    const juce::String labels[4] = { "LOW", "MID 1", "MID 2", "HIGH" };
    const juce::Colour cols[4] = {
        ReverbXLookAndFeel::cyan(),
        ReverbXLookAndFeel::magenta(),
        ReverbXLookAndFeel::amber(),
        ReverbXLookAndFeel::green()
    };

    for (int i = 0; i < 4; ++i)
    {
        float nx, ny;
        nodePosition (i, nx, ny);

        // Glow
        g.setColour (cols[i].withAlpha (0.3f));
        g.fillEllipse (nx - 12.0f, ny - 12.0f, 24.0f, 24.0f);

        // Node body
        g.setColour (cols[i]);
        g.fillEllipse (nx - 7.0f, ny - 7.0f, 14.0f, 14.0f);

        // Inner highlight
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillEllipse (nx - 3.0f, ny - 3.0f, 6.0f, 6.0f);

        // Border
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawEllipse (nx - 7.0f, ny - 7.0f, 14.0f, 14.0f, 1.2f);

        // Label
        g.setColour (ReverbXLookAndFeel::text());
        g.setFont (juce::Font (juce::FontOptions (8.5f, juce::Font::bold)));
        g.drawText (labels[i], (int) nx - 20, (int) ny + 10, 40, 12,
                    juce::Justification::centred, false);
    }

    // Left/right cut faders (low-cut / high-cut)
    {
        auto lf = leftFaderBounds();
        auto rf = rightFaderBounds();

        g.setColour (ReverbXLookAndFeel::glass().brighter (0.05f));
        g.fillRoundedRectangle (lf, 6.0f);
        g.fillRoundedRectangle (rf, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (lf, 6.0f, 1.0f);
        g.drawRoundedRectangle (rf, 6.0f, 1.0f);

        // lowcut position
        float lc = apvts.getRawParameterValue ("lowcut")->load();
        float lcT = std::log (lc / 20.0f) / std::log (40.0f);
        lcT = juce::jlimit (0.0f, 1.0f, lcT);
        float lcY = lf.getBottom() - lcT * lf.getHeight();
        g.setColour (ReverbXLookAndFeel::cyan());
        g.fillRoundedRectangle (lf.getX() + 2.0f, lcY - 4.0f, lf.getWidth() - 4.0f, 8.0f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (juce::Font (juce::FontOptions (7.0f, juce::Font::bold)));
        g.drawText ("LC", lf.toNearestInt(), juce::Justification::centred, false);

        float hc = apvts.getRawParameterValue ("highcut")->load();
        float hcT = std::log (hc / 1000.0f) / std::log (20.0f);
        hcT = juce::jlimit (0.0f, 1.0f, hcT);
        float hcY = rf.getBottom() - hcT * rf.getHeight();
        g.setColour (ReverbXLookAndFeel::green());
        g.fillRoundedRectangle (rf.getX() + 2.0f, hcY - 4.0f, rf.getWidth() - 4.0f, 8.0f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText ("HC", rf.toNearestInt(), juce::Justification::centred, false);
    }

    // Title
    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("WET EQ  (drag nodes / cut faders, dbl-click to reset)", bounds.removeFromTop (16).toNearestInt(),
                juce::Justification::centredLeft, false);
}

//==============================================================================
LogoComponent::LogoComponent()
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void LogoComponent::timerCallback()
{
    phase += 0.04f;
    if (phase > 6.2831853f) phase -= 6.2831853f;
    repaint();
}

void LogoComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float t = phase;
    const float cx = b.getX() + 26.0f;
    const float cy = b.getCentreY();

    // animated concentric reverb waves (echo rings)
    for (int i = 0; i < 5; ++i)
    {
        const float rr = 8.0f + (float) i * 7.0f + 3.0f * std::sin (t * 1.2f + (float) i * 0.9f);
        const float a = 0.55f - (float) i * 0.09f;
        juce::Colour c = (i % 2 == 0) ? ReverbXLookAndFeel::accent() : ReverbXLookAndFeel::cyan();
        const float alpha = a * (0.5f + 0.5f * std::sin (t * 1.6f + (float) i));
        g.setColour (c.withAlpha (alpha));
        g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.4f);
    }
    // central dot (sound source)
    {
        const float r = 4.0f + 1.5f * (0.5f + 0.5f * std::sin (t * 2.0f));
        g.setColour (ReverbXLookAndFeel::gold().withAlpha (0.95f));
        g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillEllipse (cx - r * 0.4f, cy - r * 0.4f, r * 0.8f, r * 0.8f);
    }

    // text
    auto textArea = b.withTrimmedLeft (56.0f);
    g.setColour (ReverbXLookAndFeel::text());
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("MUSART", textArea.removeFromTop (textArea.getHeight() * 0.55f).toNearestInt(),
                juce::Justification::bottomLeft, false);
    g.setColour (ReverbXLookAndFeel::accentSoft());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("REVERB", textArea.toNearestInt(), juce::Justification::topLeft, false);

    // subtle echo trail after text
    g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.35f));
    g.setFont (juce::Font (juce::FontOptions (9.0f)));
    g.drawText ("deep cinematic", textArea.translated (0.0f, 14.0f).toNearestInt(), juce::Justification::topLeft, false);
}

//==============================================================================
ReverbXAudioProcessorEditor::ReverbXAudioProcessorEditor (ReverbXAudioProcessor& p)
    : AudioProcessorEditor (&p), apvts (p.apvts),
      wave (p), particles (p), cubeMixer (apvts), eqDisplay (apvts), freqCut (apvts)
{
    setLookAndFeel (&lnf);
    setSize (kWidth, kHeight);

    titleLabel.setText ("MUSART REVERB", juce::dontSendNotification);

    scGRLabel.setText ("SC GR: 0.0 dB", juce::dontSendNotification);
    scGRLabel.setJustificationType (juce::Justification::centredRight);
    scGRLabel.setColour (juce::Label::textColourId, ReverbXLookAndFeel::dimText());
    scGRLabel.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    addAndMakeVisible (scGRLabel);
    titleLabel.setJustificationType (juce::Justification::centred);
    titleLabel.setColour (juce::Label::textColourId, ReverbXLookAndFeel::text());
    titleLabel.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    addAndMakeVisible (titleLabel);
    titleLabel.setVisible (false);
    addAndMakeVisible (logo);

    presetCaption.setText ("PRESET", juce::dontSendNotification);
    presetCaption.setJustificationType (juce::Justification::centredLeft);
    presetCaption.setColour (juce::Label::textColourId, ReverbXLookAndFeel::dimText());
    presetCaption.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    addAndMakeVisible (presetCaption);

    presetBox.addItemList ({ "Init", "Cinematic Hall", "Deep Space", "Dark Plate",
                             "Vocal Room", "Shimmer Cloud", "Cathedral 20s",
                             "Epic Trailer", "Dark Ambient", "Vocal Plate",
                             "Drum Room", "Airy Hall", "Frozen Cave",
                             "Small Room", "Medium Room", "Large Hall", "Plate Bright",
                             "Plate Dark", "Spring Reverb", "Gated Reverb",
                             "Non-Linear", "Reverse Tail", "Ambient Wash", "Vocal Booth",
                             "Drum Plate", "Snare Room", "Guitar Hall", "Piano Hall",
                             "Vocal Hall", "Cinematic Tail", "Infinite Pad", "Lo-Fi Room",
                             "Wide Stadium", "Tight Studio",
                             "Cinematic Wide", "Cinematic Dark", "Epic Space", "Galactic Wash",
                             "Nebula Tail", "Cosmic Hall", "Starfield Reverb",                              "Vocal Air", "Vocal Lead", "Vocal Warm",
                             "Cinematic Epic", "Cinematic Dark Hall", "Cinematic Rise", "Galactic Deep",
                             "Nebula Space", "Ambient Drone", "Vocal Intimate", "Vocal Bright",
                             "Vocal Dark", "Drum Tight", "Guitar Plate", "Piano Space",
                             "Gated Punch", "Infinite Shimmer", "Master Hall", "Cinematic Grand" }, 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "bypass", bypassButton);

    addAndMakeVisible (wave);
    addAndMakeVisible (particles);
    particles.setAlwaysOnTop (true);
    sidechainGroup.setText ("SIDECHAIN");
    sidechainGroup.setColour (juce::GroupComponent::outlineColourId, ReverbXLookAndFeel::accent().withAlpha (0.4f));
    sidechainGroup.setColour (juce::GroupComponent::textColourId, ReverbXLookAndFeel::dimText());
    addAndMakeVisible (sidechainGroup);
    addAndMakeVisible (cubeMixer);
    addAndMakeVisible (eqDisplay);
    addAndMakeVisible (freqCut);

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
            updateModeButtons();
            repaint();
        };
        addAndMakeVisible (b);
    }

    const juce::StringArray shapeNames { "CUBE", "CYL", "SPHERE", "ROOM" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = shapeButtons[(size_t) i];
        b.setButtonText (shapeNames[i]);
        b.setClickingTogglesState (false);
        b.setColour (juce::TextButton::textColourOffId, ReverbXLookAndFeel::dimText());
        b.setColour (juce::TextButton::textColourOnId, ReverbXLookAndFeel::text());
        b.onClick = [this, i]
        {
            if (auto* param = apvts.getParameter ("geom"))
                param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 ((float) i));
            cubeMixer.repaint();
        };
        addAndMakeVisible (b);
    }

    addCapsule (preDelay, "predelay", "PRE-DELAY");
    addCapsule (decay, "decay", "DECAY");
    addCapsule (size, "size", "SIZE");
    addCapsule (diffusion, "diffusion", "DIFFUSION");
    addCapsule (modRate, "modrate", "MOD RATE");
    addCapsule (modDepth, "moddepth", "MOD DEPTH");

    addCapsule (ducking, "ducking", "DUCKING");
    addCapsule (shimmer, "shimmer", "SHIMMER");
    addCapsule (pulse, "pulse", "SIDECHAIN");
    addCapsule (pulseRate, "pulserate", "SC RATE");
    addCapsule (clean, "clean", "CLEAN");
    addCapsule (air, "air", "AIR");
    addCapsule (output, "output", "OUTPUT");
    addCapsule (damp, "damp", "DAMP");
    addCapsule (width, "width", "WIDTH");

    addCapsule (scAttack, "scattack", "SC ATTACK");
    addCapsule (scRelease, "screlease", "SC RELEASE");
    addCapsule (scThreshold, "scthreshold", "SC THRESH");
    addCapsule (scRatio, "scration", "SC RATIO");

    addCapsule (dry, "drygain", "DRY");
    addCapsule (wet, "wetgain", "WET");
    addCapsule (drive, "drive", "DRIVE");

    // Pulse sync + division
    pulseSyncButton.setClickingTogglesState (true);
    pulseSyncButton.setColour (juce::TextButton::textColourOffId, ReverbXLookAndFeel::dimText());
    pulseSyncButton.setColour (juce::TextButton::textColourOnId, ReverbXLookAndFeel::text());
    addAndMakeVisible (pulseSyncButton);
    pulseSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "pulsesync", pulseSyncButton);

    pulseDivBox.addItemList ({ "1/1", "1/2", "1/2D", "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T",
                               "1/16", "1/16D", "1/16T", "1/32" }, 1);
    pulseDivBox.setSelectedId (4, juce::dontSendNotification);
    addAndMakeVisible (pulseDivBox);
    pulseDivAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        apvts, "pulsediv", pulseDivBox);

    if (auto* lowParam = apvts.getParameter ("lowcut"))
        lowCurve = std::make_unique<ToneCurve> (*lowParam, true, "LOW CUT");
    if (auto* highParam = apvts.getParameter ("highcut"))
        highCurve = std::make_unique<ToneCurve> (*highParam, false, "HIGH CUT");

    if (lowCurve != nullptr) addAndMakeVisible (*lowCurve);
    if (highCurve != nullptr) addAndMakeVisible (*highCurve);

    // EQ preset combo
    eqCaption.setText ("EQ PRESET", juce::dontSendNotification);
    eqCaption.setJustificationType (juce::Justification::centredLeft);
    eqCaption.setColour (juce::Label::textColourId, ReverbXLookAndFeel::dimText());
    eqCaption.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    addAndMakeVisible (eqCaption);

    eqPresetBox.addItemList ({ "Flat", "Vocal Presence", "Bass Boost", "Treble Air",
                               "Scoop Mids", "Mastering", "Dark / Warm", "Bright",
                               "Low Cut 100", "High Cut 8k", "Band Pass", "Notch Mids",
                               "Presence Boost", "Warmth", "Airy Top", "Deep Bass",
                               "Vocal Cut", "De-Ess", "Tilt Bright", "Tilt Dark",
                               "Radio Voice", "Telephone", "Mud Cut", "Harsh Tame",
                               "Sub Boost", "Crystalline", "Lo-Fi", "Podcast",
                               "Drum Polish", "Master Glue" }, 1);
    eqPresetBox.setSelectedId (1, juce::dontSendNotification);
    eqPresetBox.onChange = [this] { applyEQPreset (eqPresetBox.getSelectedId() - 1); };
    addAndMakeVisible (eqPresetBox);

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
    c.slider.setTooltip (name);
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

    // Reset every parameter to its default first, so each preset changes all knobs.
    set ("mode", 3.0f); set ("geom", 3.0f);
    set ("predelay", 28.0f); set ("decay", 9.0f); set ("size", 0.7f);
    set ("diffusion", 0.7f); set ("modrate", 0.8f); set ("moddepth", 0.32f); set ("mix", 0.5f);
    set ("lowcut", 80.0f); set ("highcut", 9000.0f);
    set ("ducking", 0.0f); set ("shimmer", 0.0f); set ("pulse", 0.0f);
    set ("air", 0.35f);
    set ("scattack", 10.0f); set ("screlease", 200.0f); set ("scthreshold", 0.1f); set ("scration", 4.0f);
    set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.0f);
    set ("eqlfreq", 200.0f); set ("eqlgain", 0.0f);
    set ("eqm1freq", 800.0f); set ("eqm1gain", 0.0f); set ("eqm1q", 1.0f);
    set ("eqm2freq", 3000.0f); set ("eqm2gain", 0.0f); set ("eqm2q", 1.0f);
    set ("eqhfreq", 8000.0f); set ("eqhgain", 0.0f);
    set ("pulsesync", 1.0f); set ("pulsediv", 3.0f); set ("pulserate", 1.0f);
    set ("clean", 0.0f); set ("damp", 0.35f); set ("width", 1.0f); set ("output", 0.0f);

    switch (index)
    {
        case 0:
            set ("mode", 3.0f); set ("predelay", 28.0f); set ("decay", 9.0f); set ("size", 0.7f);
            set ("diffusion", 0.7f); set ("modrate", 0.8f); set ("moddepth", 0.32f); set ("mix", 0.5f);
            set ("lowcut", 80.0f); set ("highcut", 9000.0f); set ("ducking", 0.0f); set ("shimmer", 0.0f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.35f); set ("width", 1.0f);
            set ("output", 0.0f); set ("air", 0.35f);
            set ("eqlfreq", 200.0f); set ("eqlgain", 0.0f); set ("eqm1freq", 800.0f); set ("eqm1gain", 0.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 3000.0f); set ("eqm2gain", 0.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 0.0f);
            break;

        case 1:
            set ("mode", 3.0f); set ("predelay", 48.0f); set ("decay", 18.0f); set ("size", 0.88f);
            set ("diffusion", 0.86f); set ("modrate", 0.42f); set ("moddepth", 0.5f); set ("mix", 0.55f);
            set ("lowcut", 55.0f); set ("highcut", 7200.0f); set ("ducking", 0.25f); set ("shimmer", 0.0f);
            set ("pulse", 0.0f); set ("clean", 0.1f); set ("damp", 0.28f); set ("width", 1.45f);
            set ("air", 0.4f);
            set ("eqlfreq", 180.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 600.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2500.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.2f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 4.0f);
            break;

        case 2:
            set ("mode", 3.0f); set ("predelay", 85.0f); set ("decay", 38.0f); set ("size", 1.0f);
            set ("diffusion", 0.95f); set ("modrate", 0.22f); set ("moddepth", 0.62f); set ("mix", 0.62f);
            set ("lowcut", 42.0f); set ("highcut", 5600.0f); set ("ducking", 0.15f); set ("shimmer", 0.18f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.2f); set ("width", 1.7f);
            set ("air", 0.25f);
            set ("eqlfreq", 60.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 400.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 1800.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -3.0f);
            break;

        case 3:
            set ("mode", 2.0f); set ("predelay", 14.0f); set ("decay", 6.5f); set ("size", 0.72f);
            set ("diffusion", 0.92f); set ("modrate", 1.1f); set ("moddepth", 0.3f); set ("mix", 0.45f);
            set ("lowcut", 160.0f); set ("highcut", 4600.0f); set ("damp", 0.72f); set ("width", 1.1f);
            set ("air", 0.2f);
            set ("eqlfreq", 250.0f); set ("eqlgain", -2.0f); set ("eqm1freq", 900.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.5f); set ("eqm2freq", 2200.0f); set ("eqm2gain", 1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5000.0f); set ("eqhgain", -4.0f);
            break;

        case 4:
            set ("mode", 0.0f); set ("predelay", 18.0f); set ("decay", 1.4f); set ("size", 0.45f);
            set ("diffusion", 0.6f); set ("modrate", 1.4f); set ("moddepth", 0.25f); set ("mix", 0.3f);
            set ("lowcut", 180.0f); set ("highcut", 9500.0f); set ("ducking", 0.65f); set ("clean", 0.4f);
            set ("damp", 0.4f); set ("width", 1.0f); set ("air", 0.5f);
            set ("eqlfreq", 300.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 1200.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 4000.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10000.0f); set ("eqhgain", 3.0f);
            break;

        case 5:
            set ("mode", 4.0f); set ("predelay", 36.0f); set ("decay", 26.0f); set ("size", 0.95f);
            set ("diffusion", 0.9f); set ("modrate", 0.3f); set ("moddepth", 0.55f); set ("mix", 0.6f);
            set ("lowcut", 120.0f); set ("highcut", 8000.0f); set ("shimmer", 0.55f);
            set ("damp", 0.3f); set ("width", 1.6f); set ("air", 0.45f);
            set ("eqlfreq", 150.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 700.0f); set ("eqm1gain", 0.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7000.0f); set ("eqhgain", 5.0f);
            break;

        case 6:
            set ("mode", 3.0f); set ("predelay", 65.0f); set ("decay", 21.0f); set ("size", 1.0f);
            set ("diffusion", 0.9f); set ("modrate", 0.35f); set ("moddepth", 0.45f); set ("mix", 0.52f);
            set ("lowcut", 50.0f); set ("highcut", 8200.0f); set ("ducking", 0.2f);
            set ("damp", 0.18f); set ("width", 1.5f); set ("air", 0.35f);
            set ("eqlfreq", 100.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 500.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 1500.0f); set ("eqm2gain", 0.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 2.0f);
            break;

        case 7:
            set ("mode", 3.0f); set ("predelay", 95.0f); set ("decay", 42.0f); set ("size", 1.0f);
            set ("diffusion", 0.98f); set ("modrate", 0.18f); set ("moddepth", 0.7f); set ("mix", 0.68f);
            set ("lowcut", 38.0f); set ("highcut", 6200.0f); set ("ducking", 0.1f); set ("shimmer", 0.22f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.15f); set ("width", 1.85f);
            set ("air", 0.3f);
            set ("eqlfreq", 40.0f); set ("eqlgain", 4.0f); set ("eqm1freq", 300.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1200.0f); set ("eqm2gain", -1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -4.0f);
            break;

        case 8:
            set ("mode", 3.0f); set ("predelay", 120.0f); set ("decay", 55.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.12f); set ("moddepth", 0.8f); set ("mix", 0.75f);
            set ("lowcut", 30.0f); set ("highcut", 4800.0f); set ("ducking", 0.05f); set ("shimmer", 0.35f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.12f); set ("width", 2.0f);
            set ("air", 0.2f);
            set ("eqlfreq", 35.0f); set ("eqlgain", 5.0f); set ("eqm1freq", 250.0f); set ("eqm1gain", 2.5f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 900.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4800.0f); set ("eqhgain", -6.0f);
            break;

        case 9:
            set ("mode", 1.0f); set ("predelay", 22.0f); set ("decay", 3.5f); set ("size", 0.6f);
            set ("diffusion", 0.85f); set ("modrate", 1.6f); set ("moddepth", 0.2f); set ("mix", 0.35f);
            set ("lowcut", 200.0f); set ("highcut", 10000.0f); set ("ducking", 0.7f); set ("clean", 0.5f);
            set ("damp", 0.5f); set ("width", 1.0f); set ("air", 0.6f);
            set ("eqlfreq", 250.0f); set ("eqlgain", -5.0f); set ("eqm1freq", 1000.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3500.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10000.0f); set ("eqhgain", 4.0f);
            break;

        case 10:
            set ("mode", 0.0f); set ("predelay", 8.0f); set ("decay", 0.9f); set ("size", 0.35f);
            set ("diffusion", 0.5f); set ("modrate", 2.0f); set ("moddepth", 0.15f); set ("mix", 0.25f);
            set ("lowcut", 120.0f); set ("highcut", 12000.0f); set ("ducking", 0.8f); set ("clean", 0.6f);
            set ("damp", 0.45f); set ("width", 1.0f); set ("air", 0.55f);
            set ("eqlfreq", 180.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 600.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2500.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 3.0f);
            break;

        case 11:
            set ("mode", 3.0f); set ("predelay", 55.0f); set ("decay", 14.0f); set ("size", 0.85f);
            set ("diffusion", 0.88f); set ("modrate", 0.5f); set ("moddepth", 0.4f); set ("mix", 0.5f);
            set ("lowcut", 60.0f); set ("highcut", 14000.0f); set ("ducking", 0.2f); set ("shimmer", 0.1f);
            set ("damp", 0.22f); set ("width", 1.5f); set ("air", 0.85f);
            set ("eqlfreq", 120.0f); set ("eqlgain", 1.0f); set ("eqm1freq", 500.0f); set ("eqm1gain", 0.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 1500.0f); set ("eqm2gain", 1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 12000.0f); set ("eqhgain", 6.0f);
            break;

        case 12:
            set ("mode", 3.0f); set ("predelay", 140.0f); set ("decay", 48.0f); set ("size", 1.0f);
            set ("diffusion", 0.95f); set ("modrate", 0.08f); set ("moddepth", 0.9f); set ("mix", 0.7f);
            set ("lowcut", 40.0f); set ("highcut", 3800.0f); set ("shimmer", 0.45f);
            set ("damp", 0.1f); set ("width", 1.9f); set ("air", 0.1f);
            set ("eqlfreq", 45.0f); set ("eqlgain", 4.0f); set ("eqm1freq", 200.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 800.0f); set ("eqm2gain", 1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 3800.0f); set ("eqhgain", -5.0f);
            break;

        case 13: // Small Room
            set ("mode", 0.0f); set ("predelay", 8.0f); set ("decay", 0.8f); set ("size", 0.25f);
            set ("diffusion", 0.55f); set ("modrate", 1.8f); set ("moddepth", 0.2f); set ("mix", 0.28f);
            set ("lowcut", 150.0f); set ("highcut", 11000.0f); set ("ducking", 0.5f); set ("clean", 0.5f);
            set ("damp", 0.5f); set ("width", 0.9f); set ("air", 0.45f); set ("output", 0.0f);
            set ("eqlfreq", 200.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 900.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3500.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 2.0f);
            break;
        case 14: // Medium Room
            set ("mode", 0.0f); set ("predelay", 16.0f); set ("decay", 1.8f); set ("size", 0.45f);
            set ("diffusion", 0.7f); set ("modrate", 1.2f); set ("moddepth", 0.25f); set ("mix", 0.32f);
            set ("lowcut", 120.0f); set ("highcut", 9500.0f); set ("ducking", 0.3f); set ("clean", 0.3f);
            set ("damp", 0.4f); set ("width", 1.0f); set ("air", 0.4f); set ("output", 0.0f);
            set ("eqlfreq", 180.0f); set ("eqlgain", -2.0f); set ("eqm1freq", 700.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2500.0f); set ("eqm2gain", 1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 2.0f);
            break;
        case 15: // Large Hall
            set ("mode", 3.0f); set ("predelay", 60.0f); set ("decay", 24.0f); set ("size", 0.95f);
            set ("diffusion", 0.92f); set ("modrate", 0.35f); set ("moddepth", 0.5f); set ("mix", 0.5f);
            set ("lowcut", 45.0f); set ("highcut", 6500.0f); set ("ducking", 0.15f); set ("shimmer", 0.1f);
            set ("damp", 0.22f); set ("width", 1.6f); set ("air", 0.3f); set ("output", 0.0f);
            set ("eqlfreq", 80.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 500.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 1800.0f); set ("eqm2gain", -1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -2.0f);
            break;
        case 16: // Plate Bright
            set ("mode", 1.0f); set ("predelay", 12.0f); set ("decay", 2.5f); set ("size", 0.6f);
            set ("diffusion", 0.9f); set ("modrate", 1.5f); set ("moddepth", 0.35f); set ("mix", 0.4f);
            set ("lowcut", 200.0f); set ("highcut", 12000.0f); set ("damp", 0.25f); set ("width", 1.2f);
            set ("air", 0.75f); set ("output", 0.0f);
            set ("eqlfreq", 150.0f); set ("eqlgain", -2.0f); set ("eqm1freq", 800.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 3000.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.2f);
            set ("eqhfreq", 11000.0f); set ("eqhgain", 5.0f);
            break;
        case 17: // Plate Dark
            set ("mode", 2.0f); set ("predelay", 20.0f); set ("decay", 4.0f); set ("size", 0.7f);
            set ("diffusion", 0.85f); set ("modrate", 0.9f); set ("moddepth", 0.3f); set ("mix", 0.42f);
            set ("lowcut", 180.0f); set ("highcut", 5500.0f); set ("damp", 0.7f); set ("width", 1.1f);
            set ("air", 0.15f); set ("output", 0.0f);
            set ("eqlfreq", 120.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 600.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5000.0f); set ("eqhgain", -5.0f);
            break;
        case 18: // Spring Reverb
            set ("mode", 1.0f); set ("predelay", 5.0f); set ("decay", 1.6f); set ("size", 0.5f);
            set ("diffusion", 0.4f); set ("modrate", 2.5f); set ("moddepth", 0.6f); set ("mix", 0.45f);
            set ("lowcut", 300.0f); set ("highcut", 7000.0f); set ("damp", 0.55f); set ("width", 0.8f);
            set ("air", 0.2f); set ("output", 0.0f);
            set ("eqlfreq", 250.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 1200.0f); set ("eqm1gain", 2.5f);
            set ("eqm1q", 2.0f); set ("eqm2freq", 2800.0f); set ("eqm2gain", 1.0f); set ("eqm2q", 1.5f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -3.0f);
            break;
        case 19: // Gated Reverb
            set ("mode", 0.0f); set ("predelay", 10.0f); set ("decay", 0.6f); set ("size", 0.5f);
            set ("diffusion", 0.8f); set ("modrate", 1.0f); set ("moddepth", 0.2f); set ("mix", 0.6f);
            set ("lowcut", 100.0f); set ("highcut", 8000.0f); set ("ducking", 0.85f); set ("clean", 0.9f);
            set ("damp", 0.35f); set ("width", 1.3f); set ("air", 0.4f); set ("output", 0.0f);
            set ("eqlfreq", 100.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 500.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7000.0f); set ("eqhgain", 1.0f);
            break;
        case 20: // Non-Linear
            set ("mode", 0.0f); set ("predelay", 6.0f); set ("decay", 0.4f); set ("size", 0.4f);
            set ("diffusion", 0.95f); set ("modrate", 0.6f); set ("moddepth", 0.4f); set ("mix", 0.7f);
            set ("lowcut", 120.0f); set ("highcut", 9000.0f); set ("ducking", 0.9f); set ("clean", 0.95f);
            set ("damp", 0.3f); set ("width", 1.1f); set ("air", 0.35f); set ("output", 0.0f);
            set ("eqlfreq", 90.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 400.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 0.9f); set ("eqm2freq", 1500.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 2.0f);
            break;
        case 21: // Reverse Tail
            set ("mode", 3.0f); set ("predelay", 80.0f); set ("decay", 12.0f); set ("size", 0.8f);
            set ("diffusion", 0.9f); set ("modrate", 0.2f); set ("moddepth", 0.7f); set ("mix", 0.55f);
            set ("lowcut", 60.0f); set ("highcut", 6000.0f); set ("shimmer", 0.6f); set ("ducking", 0.2f);
            set ("damp", 0.15f); set ("width", 1.8f); set ("air", 0.2f); set ("output", 0.0f);
            set ("eqlfreq", 50.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 300.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1200.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5000.0f); set ("eqhgain", -4.0f);
            break;
        case 22: // Ambient Wash
            set ("mode", 3.0f); set ("predelay", 50.0f); set ("decay", 32.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.15f); set ("moddepth", 0.8f); set ("mix", 0.6f);
            set ("lowcut", 50.0f); set ("highcut", 7000.0f); set ("shimmer", 0.35f); set ("ducking", 0.1f);
            set ("damp", 0.18f); set ("width", 1.9f); set ("air", 0.25f); set ("output", 0.0f);
            set ("eqlfreq", 60.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 400.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1500.0f); set ("eqm2gain", -1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -3.0f);
            break;
        case 23: // Vocal Booth
            set ("mode", 0.0f); set ("predelay", 12.0f); set ("decay", 1.0f); set ("size", 0.3f);
            set ("diffusion", 0.6f); set ("modrate", 1.6f); set ("moddepth", 0.2f); set ("mix", 0.22f);
            set ("lowcut", 200.0f); set ("highcut", 9000.0f); set ("ducking", 0.75f); set ("clean", 0.6f);
            set ("damp", 0.45f); set ("width", 1.0f); set ("air", 0.5f); set ("output", 0.0f);
            set ("eqlfreq", 200.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 1000.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3500.0f); set ("eqm2gain", 2.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 3.0f);
            break;
        case 24: // Drum Plate
            set ("mode", 1.0f); set ("predelay", 6.0f); set ("decay", 1.2f); set ("size", 0.55f);
            set ("diffusion", 0.9f); set ("modrate", 1.8f); set ("moddepth", 0.25f); set ("mix", 0.35f);
            set ("lowcut", 120.0f); set ("highcut", 9000.0f); set ("ducking", 0.8f); set ("clean", 0.5f);
            set ("damp", 0.3f); set ("width", 1.1f); set ("air", 0.4f); set ("output", 0.0f);
            set ("eqlfreq", 100.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 600.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2500.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 2.0f);
            break;
        case 25: // Snare Room
            set ("mode", 0.0f); set ("predelay", 8.0f); set ("decay", 0.7f); set ("size", 0.4f);
            set ("diffusion", 0.75f); set ("modrate", 2.0f); set ("moddepth", 0.2f); set ("mix", 0.4f);
            set ("lowcut", 180.0f); set ("highcut", 8500.0f); set ("ducking", 0.85f); set ("clean", 0.7f);
            set ("damp", 0.4f); set ("width", 1.0f); set ("air", 0.45f); set ("output", 0.0f);
            set ("eqlfreq", 150.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 800.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 1.3f); set ("eqm2freq", 3000.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7500.0f); set ("eqhgain", 2.0f);
            break;
        case 26: // Guitar Hall
            set ("mode", 3.0f); set ("predelay", 30.0f); set ("decay", 6.0f); set ("size", 0.75f);
            set ("diffusion", 0.88f); set ("modrate", 0.6f); set ("moddepth", 0.4f); set ("mix", 0.38f);
            set ("lowcut", 100.0f); set ("highcut", 7500.0f); set ("ducking", 0.25f); set ("shimmer", 0.05f);
            set ("damp", 0.3f); set ("width", 1.3f); set ("air", 0.4f); set ("output", 0.0f);
            set ("eqlfreq", 120.0f); set ("eqlgain", 1.0f); set ("eqm1freq", 500.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7000.0f); set ("eqhgain", 2.0f);
            break;
        case 27: // Piano Hall
            set ("mode", 3.0f); set ("predelay", 40.0f); set ("decay", 8.0f); set ("size", 0.85f);
            set ("diffusion", 0.9f); set ("modrate", 0.4f); set ("moddepth", 0.35f); set ("mix", 0.42f);
            set ("lowcut", 80.0f); set ("highcut", 9000.0f); set ("ducking", 0.2f); set ("shimmer", 0.08f);
            set ("damp", 0.25f); set ("width", 1.5f); set ("air", 0.5f); set ("output", 0.0f);
            set ("eqlfreq", 100.0f); set ("eqlgain", 1.0f); set ("eqm1freq", 400.0f); set ("eqm1gain", 0.5f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 2500.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10000.0f); set ("eqhgain", 3.0f);
            break;
        case 28: // Vocal Hall
            set ("mode", 3.0f); set ("predelay", 35.0f); set ("decay", 5.0f); set ("size", 0.8f);
            set ("diffusion", 0.85f); set ("modrate", 0.5f); set ("moddepth", 0.4f); set ("mix", 0.4f);
            set ("lowcut", 120.0f); set ("highcut", 8500.0f); set ("ducking", 0.35f); set ("clean", 0.2f);
            set ("damp", 0.35f); set ("width", 1.4f); set ("air", 0.55f); set ("output", 0.0f);
            set ("eqlfreq", 180.0f); set ("eqlgain", -2.0f); set ("eqm1freq", 700.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3000.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 4.0f);
            break;
        case 29: // Cinematic Tail
            set ("mode", 3.0f); set ("predelay", 70.0f); set ("decay", 28.0f); set ("size", 1.0f);
            set ("diffusion", 0.95f); set ("modrate", 0.25f); set ("moddepth", 0.6f); set ("mix", 0.58f);
            set ("lowcut", 40.0f); set ("highcut", 6000.0f); set ("ducking", 0.15f); set ("shimmer", 0.2f);
            set ("damp", 0.15f); set ("width", 1.8f); set ("air", 0.3f); set ("output", 1.0f);
            set ("eqlfreq", 50.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 300.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1200.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5500.0f); set ("eqhgain", -3.0f);
            break;
        case 30: // Infinite Pad
            set ("mode", 4.0f); set ("predelay", 90.0f); set ("decay", 55.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.1f); set ("moddepth", 0.9f); set ("mix", 0.7f);
            set ("lowcut", 35.0f); set ("highcut", 5000.0f); set ("shimmer", 0.5f); set ("ducking", 0.05f);
            set ("damp", 0.1f); set ("width", 2.0f); set ("air", 0.15f); set ("output", 0.0f);
            set ("eqlfreq", 40.0f); set ("eqlgain", 4.0f); set ("eqm1freq", 200.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 900.0f); set ("eqm2gain", -1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4500.0f); set ("eqhgain", -5.0f);
            break;
        case 31: // Lo-Fi Room
            set ("mode", 0.0f); set ("predelay", 14.0f); set ("decay", 1.5f); set ("size", 0.35f);
            set ("diffusion", 0.5f); set ("modrate", 2.5f); set ("moddepth", 0.5f); set ("mix", 0.4f);
            set ("lowcut", 300.0f); set ("highcut", 3500.0f); set ("ducking", 0.4f); set ("clean", 0.4f);
            set ("damp", 0.75f); set ("width", 0.7f); set ("air", 0.05f); set ("output", -2.0f);
            set ("eqlfreq", 300.0f); set ("eqlgain", -5.0f); set ("eqm1freq", 900.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 2.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", -4.0f); set ("eqm2q", 1.5f);
            set ("eqhfreq", 3500.0f); set ("eqhgain", -8.0f);
            break;
        case 32: // Wide Stadium
            set ("mode", 3.0f); set ("predelay", 100.0f); set ("decay", 18.0f); set ("size", 1.0f);
            set ("diffusion", 0.98f); set ("modrate", 0.12f); set ("moddepth", 0.75f); set ("mix", 0.62f);
            set ("lowcut", 30.0f); set ("highcut", 10000.0f); set ("ducking", 0.1f); set ("shimmer", 0.15f);
            set ("damp", 0.12f); set ("width", 2.0f); set ("air", 0.6f); set ("output", 1.0f);
            set ("eqlfreq", 45.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 250.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 1000.0f); set ("eqm2gain", 1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 3.0f);
            break;
        case 33: // Tight Studio
            set ("mode", 0.0f); set ("predelay", 6.0f); set ("decay", 0.5f); set ("size", 0.2f);
            set ("diffusion", 0.6f); set ("modrate", 2.2f); set ("moddepth", 0.15f); set ("mix", 0.25f);
            set ("lowcut", 150.0f); set ("highcut", 12000.0f); set ("ducking", 0.6f); set ("clean", 0.7f);
            set ("damp", 0.5f); set ("width", 0.85f); set ("air", 0.5f); set ("output", 0.0f);
            set ("eqlfreq", 200.0f); set ("eqlgain", -3.0f); set ("eqm1freq", 900.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3500.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10000.0f); set ("eqhgain", 2.0f);
            break;

        case 34: // Cinematic Wide
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 75.0f); set ("decay", 30.0f); set ("size", 1.0f);
            set ("diffusion", 0.96f); set ("modrate", 0.2f); set ("moddepth", 0.65f); set ("mix", 0.6f);
            set ("lowcut", 45.0f); set ("highcut", 7000.0f); set ("ducking", 0.12f); set ("shimmer", 0.25f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.18f); set ("width", 1.9f); set ("air", 0.35f); set ("output", 1.0f);
            set ("scattack", 12.0f); set ("screlease", 300.0f); set ("scthreshold", 0.12f); set ("scration", 3.0f);
            set ("drygain", 0.9f); set ("wetgain", 1.15f); set ("drive", 0.1f);
            set ("eqlfreq", 50.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 300.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1200.0f); set ("eqm2gain", -1.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -3.0f);
            break;
        case 35: // Cinematic Dark
            set ("mode", 3.0f); set ("geom", 2.0f); set ("predelay", 50.0f); set ("decay", 22.0f); set ("size", 0.9f);
            set ("diffusion", 0.9f); set ("modrate", 0.3f); set ("moddepth", 0.5f); set ("mix", 0.55f);
            set ("lowcut", 120.0f); set ("highcut", 4500.0f); set ("ducking", 0.2f); set ("shimmer", 0.05f);
            set ("pulse", 0.0f); set ("clean", 0.1f); set ("damp", 0.6f); set ("width", 1.4f); set ("air", 0.15f); set ("output", -1.0f);
            set ("scattack", 15.0f); set ("screlease", 250.0f); set ("scthreshold", 0.15f); set ("scration", 4.0f);
            set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.15f);
            set ("eqlfreq", 120.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 600.0f); set ("eqm1gain", 0.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2000.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4500.0f); set ("eqhgain", -6.0f);
            break;
        case 36: // Epic Space
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 110.0f); set ("decay", 48.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.1f); set ("moddepth", 0.85f); set ("mix", 0.7f);
            set ("lowcut", 30.0f); set ("highcut", 5200.0f); set ("ducking", 0.05f); set ("shimmer", 0.4f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.1f); set ("width", 2.0f); set ("air", 0.2f); set ("output", 0.0f);
            set ("scattack", 20.0f); set ("screlease", 500.0f); set ("scthreshold", 0.08f); set ("scration", 2.0f);
            set ("drygain", 0.8f); set ("wetgain", 1.3f); set ("drive", 0.0f);
            set ("eqlfreq", 40.0f); set ("eqlgain", 4.0f); set ("eqm1freq", 220.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 900.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5000.0f); set ("eqhgain", -5.0f);
            break;
        case 37: // Galactic Wash
            set ("mode", 4.0f); set ("geom", 1.0f); set ("predelay", 95.0f); set ("decay", 55.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.08f); set ("moddepth", 0.9f); set ("mix", 0.75f);
            set ("lowcut", 25.0f); set ("highcut", 4800.0f); set ("ducking", 0.03f); set ("shimmer", 0.55f);
            set ("pulse", 0.1f); set ("clean", 0.0f); set ("damp", 0.08f); set ("width", 2.0f); set ("air", 0.1f); set ("output", 0.0f);
            set ("scattack", 25.0f); set ("screlease", 600.0f); set ("scthreshold", 0.05f); set ("scration", 2.0f);
            set ("drygain", 0.7f); set ("wetgain", 1.4f); set ("drive", 0.0f);
            set ("eqlfreq", 35.0f); set ("eqlgain", 5.0f); set ("eqm1freq", 180.0f); set ("eqm1gain", 2.5f);
            set ("eqm1q", 0.5f); set ("eqm2freq", 700.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4200.0f); set ("eqhgain", -7.0f);
            break;
        case 38: // Nebula Tail
            set ("mode", 3.0f); set ("geom", 0.0f); set ("predelay", 130.0f); set ("decay", 60.0f); set ("size", 1.0f);
            set ("diffusion", 0.98f); set ("modrate", 0.06f); set ("moddepth", 0.95f); set ("mix", 0.8f);
            set ("lowcut", 28.0f); set ("highcut", 4000.0f); set ("ducking", 0.02f); set ("shimmer", 0.6f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.05f); set ("width", 2.0f); set ("air", 0.05f); set ("output", -2.0f);
            set ("scattack", 30.0f); set ("screlease", 800.0f); set ("scthreshold", 0.04f); set ("scration", 1.5f);
            set ("drygain", 0.6f); set ("wetgain", 1.5f); set ("drive", 0.0f);
            set ("eqlfreq", 30.0f); set ("eqlgain", 6.0f); set ("eqm1freq", 150.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 0.5f); set ("eqm2freq", 600.0f); set ("eqm2gain", -2.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 3800.0f); set ("eqhgain", -8.0f);
            break;
        case 39: // Cosmic Hall
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 80.0f); set ("decay", 35.0f); set ("size", 1.0f);
            set ("diffusion", 0.97f); set ("modrate", 0.15f); set ("moddepth", 0.7f); set ("mix", 0.65f);
            set ("lowcut", 40.0f); set ("highcut", 6000.0f); set ("ducking", 0.1f); set ("shimmer", 0.3f);
            set ("pulse", 0.0f); set ("clean", 0.05f); set ("damp", 0.12f); set ("width", 1.85f); set ("air", 0.25f); set ("output", 0.0f);
            set ("scattack", 18.0f); set ("screlease", 400.0f); set ("scthreshold", 0.1f); set ("scration", 2.5f);
            set ("drygain", 0.85f); set ("wetgain", 1.2f); set ("drive", 0.05f);
            set ("eqlfreq", 45.0f); set ("eqlgain", 3.5f); set ("eqm1freq", 280.0f); set ("eqm1gain", 1.8f);
            set ("eqm1q", 0.65f); set ("eqm2freq", 1100.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5500.0f); set ("eqhgain", -4.0f);
            break;
        case 40: // Starfield Reverb
            set ("mode", 4.0f); set ("geom", 1.0f); set ("predelay", 100.0f); set ("decay", 45.0f); set ("size", 1.0f);
            set ("diffusion", 0.99f); set ("modrate", 0.12f); set ("moddepth", 0.8f); set ("mix", 0.72f);
            set ("lowcut", 32.0f); set ("highcut", 5000.0f); set ("ducking", 0.04f); set ("shimmer", 0.7f);
            set ("pulse", 0.15f); set ("clean", 0.0f); set ("damp", 0.06f); set ("width", 2.0f); set ("air", 0.15f); set ("output", 0.0f);
            set ("scattack", 22.0f); set ("screlease", 550.0f); set ("scthreshold", 0.06f); set ("scration", 2.0f);
            set ("drygain", 0.75f); set ("wetgain", 1.35f); set ("drive", 0.0f);
            set ("pulsesync", 1.0f); set ("pulsediv", 4.0f); set ("pulserate", 0.5f);
            set ("eqlfreq", 38.0f); set ("eqlgain", 4.5f); set ("eqm1freq", 200.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.55f); set ("eqm2freq", 800.0f); set ("eqm2gain", -1.8f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4600.0f); set ("eqhgain", -6.0f);
            break;
        case 41: // Vocal Air
            set ("mode", 1.0f); set ("geom", 3.0f); set ("predelay", 20.0f); set ("decay", 2.2f); set ("size", 0.6f);
            set ("diffusion", 0.8f); set ("modrate", 1.2f); set ("moddepth", 0.3f); set ("mix", 0.3f);
            set ("lowcut", 160.0f); set ("highcut", 11000.0f); set ("ducking", 0.6f); set ("clean", 0.4f);
            set ("damp", 0.35f); set ("width", 1.2f); set ("air", 0.85f); set ("output", 1.0f);
            set ("scattack", 8.0f); set ("screlease", 120.0f); set ("scthreshold", 0.2f); set ("scration", 5.0f);
            set ("drygain", 1.05f); set ("wetgain", 0.9f); set ("drive", 0.0f);
            set ("eqlfreq", 180.0f); set ("eqlgain", -3.5f); set ("eqm1freq", 900.0f); set ("eqm1gain", 2.5f);
            set ("eqm1q", 1.1f); set ("eqm2freq", 3200.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 11000.0f); set ("eqhgain", 5.0f);
            break;
        case 42: // Vocal Lead
            set ("mode", 1.0f); set ("geom", 3.0f); set ("predelay", 18.0f); set ("decay", 1.8f); set ("size", 0.55f);
            set ("diffusion", 0.75f); set ("modrate", 1.4f); set ("moddepth", 0.25f); set ("mix", 0.28f);
            set ("lowcut", 180.0f); set ("highcut", 10000.0f); set ("ducking", 0.7f); set ("clean", 0.55f);
            set ("damp", 0.4f); set ("width", 1.1f); set ("air", 0.6f); set ("output", 0.5f);
            set ("scattack", 6.0f); set ("screlease", 100.0f); set ("scthreshold", 0.25f); set ("scration", 6.0f);
            set ("drygain", 1.1f); set ("wetgain", 0.85f); set ("drive", 0.05f);
            set ("eqlfreq", 200.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 1100.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 1.3f); set ("eqm2freq", 3800.0f); set ("eqm2gain", 2.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9500.0f); set ("eqhgain", 4.0f);
            break;
        case 43: // Vocal Warm
            set ("mode", 2.0f); set ("geom", 3.0f); set ("predelay", 25.0f); set ("decay", 3.5f); set ("size", 0.65f);
            set ("diffusion", 0.82f); set ("modrate", 0.9f); set ("moddepth", 0.35f); set ("mix", 0.32f);
            set ("lowcut", 140.0f); set ("highcut", 8000.0f); set ("ducking", 0.5f); set ("clean", 0.3f);
            set ("damp", 0.5f); set ("width", 1.0f); set ("air", 0.3f); set ("output", 0.0f);
            set ("scattack", 10.0f); set ("screlease", 180.0f); set ("scthreshold", 0.18f); set ("scration", 4.0f);
            set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.0f);
            set ("eqlfreq", 150.0f); set ("eqlgain", 1.5f); set ("eqm1freq", 700.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2500.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7000.0f); set ("eqhgain", -2.0f);
            break;

        case 44: // Cinematic Epic
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 80.0f); set ("decay", 32.0f); set ("size", 1.0f);
            set ("diffusion", 0.97f); set ("modrate", 0.18f); set ("moddepth", 0.7f); set ("mix", 0.62f);
            set ("lowcut", 40.0f); set ("highcut", 6500.0f); set ("ducking", 0.12f); set ("shimmer", 0.3f);
            set ("pulse", 0.0f); set ("clean", 0.05f); set ("damp", 0.15f); set ("width", 1.9f); set ("air", 0.3f); set ("output", 1.0f);
            set ("scattack", 16.0f); set ("screlease", 350.0f); set ("scthreshold", 0.1f); set ("scration", 3.0f);
            set ("drygain", 0.85f); set ("wetgain", 1.2f); set ("drive", 0.08f);
            set ("eqlfreq", 45.0f); set ("eqlgain", 3.5f); set ("eqm1freq", 280.0f); set ("eqm1gain", 1.8f);
            set ("eqm1q", 0.7f); set ("eqm2freq", 1100.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6000.0f); set ("eqhgain", -4.0f);
            break;
        case 45: // Cinematic Dark Hall
            set ("mode", 3.0f); set ("geom", 2.0f); set ("predelay", 60.0f); set ("decay", 26.0f); set ("size", 0.95f);
            set ("diffusion", 0.92f); set ("modrate", 0.25f); set ("moddepth", 0.55f); set ("mix", 0.58f);
            set ("lowcut", 100.0f); set ("highcut", 4200.0f); set ("ducking", 0.18f); set ("shimmer", 0.08f);
            set ("pulse", 0.0f); set ("clean", 0.15f); set ("damp", 0.55f); set ("width", 1.5f); set ("air", 0.12f); set ("output", -1.0f);
            set ("scattack", 14.0f); set ("screlease", 280.0f); set ("scthreshold", 0.14f); set ("scration", 4.0f);
            set ("drygain", 1.0f); set ("wetgain", 1.05f); set ("drive", 0.12f);
            set ("eqlfreq", 110.0f); set ("eqlgain", 2.0f); set ("eqm1freq", 550.0f); set ("eqm1gain", 0.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 1800.0f); set ("eqm2gain", -2.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4000.0f); set ("eqhgain", -7.0f);
            break;
        case 46: // Cinematic Rise
            set ("mode", 4.0f); set ("geom", 3.0f); set ("predelay", 90.0f); set ("decay", 40.0f); set ("size", 1.0f);
            set ("diffusion", 0.99f); set ("modrate", 0.12f); set ("moddepth", 0.8f); set ("mix", 0.68f);
            set ("lowcut", 35.0f); set ("highcut", 5800.0f); set ("ducking", 0.08f); set ("shimmer", 0.45f);
            set ("pulse", 0.2f); set ("clean", 0.0f); set ("damp", 0.1f); set ("width", 2.0f); set ("air", 0.25f); set ("output", 0.5f);
            set ("scattack", 20.0f); set ("screlease", 450.0f); set ("scthreshold", 0.09f); set ("scration", 2.5f);
            set ("drygain", 0.8f); set ("wetgain", 1.3f); set ("drive", 0.05f);
            set ("pulsesync", 1.0f); set ("pulsediv", 4.0f); set ("pulserate", 0.5f);
            set ("eqlfreq", 40.0f); set ("eqlgain", 4.0f); set ("eqm1freq", 220.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 900.0f); set ("eqm2gain", -1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 5500.0f); set ("eqhgain", -5.0f);
            break;
        case 47: // Galactic Deep
            set ("mode", 3.0f); set ("geom", 1.0f); set ("predelay", 120.0f); set ("decay", 58.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.07f); set ("moddepth", 0.92f); set ("mix", 0.78f);
            set ("lowcut", 22.0f); set ("highcut", 4500.0f); set ("ducking", 0.02f); set ("shimmer", 0.5f);
            set ("pulse", 0.08f); set ("clean", 0.0f); set ("damp", 0.06f); set ("width", 2.0f); set ("air", 0.08f); set ("output", -1.5f);
            set ("scattack", 28.0f); set ("screlease", 700.0f); set ("scthreshold", 0.04f); set ("scration", 1.8f);
            set ("drygain", 0.65f); set ("wetgain", 1.45f); set ("drive", 0.0f);
            set ("eqlfreq", 28.0f); set ("eqlgain", 5.5f); set ("eqm1freq", 160.0f); set ("eqm1gain", 2.8f);
            set ("eqm1q", 0.5f); set ("eqm2freq", 650.0f); set ("eqm2gain", -2.2f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4000.0f); set ("eqhgain", -8.0f);
            break;
        case 48: // Nebula Space
            set ("mode", 4.0f); set ("geom", 0.0f); set ("predelay", 140.0f); set ("decay", 60.0f); set ("size", 1.0f);
            set ("diffusion", 0.99f); set ("modrate", 0.05f); set ("moddepth", 0.95f); set ("mix", 0.82f);
            set ("lowcut", 20.0f); set ("highcut", 3800.0f); set ("ducking", 0.01f); set ("shimmer", 0.65f);
            set ("pulse", 0.0f); set ("clean", 0.0f); set ("damp", 0.04f); set ("width", 2.0f); set ("air", 0.05f); set ("output", -2.0f);
            set ("scattack", 32.0f); set ("screlease", 850.0f); set ("scthreshold", 0.03f); set ("scration", 1.5f);
            set ("drygain", 0.55f); set ("wetgain", 1.55f); set ("drive", 0.0f);
            set ("eqlfreq", 25.0f); set ("eqlgain", 6.0f); set ("eqm1freq", 140.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 0.45f); set ("eqm2freq", 550.0f); set ("eqm2gain", -2.8f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 3500.0f); set ("eqhgain", -9.0f);
            break;
        case 49: // Ambient Drone
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 100.0f); set ("decay", 50.0f); set ("size", 1.0f);
            set ("diffusion", 1.0f); set ("modrate", 0.09f); set ("moddepth", 0.88f); set ("mix", 0.72f);
            set ("lowcut", 30.0f); set ("highcut", 5000.0f); set ("ducking", 0.05f); set ("shimmer", 0.4f);
            set ("pulse", 0.12f); set ("clean", 0.0f); set ("damp", 0.08f); set ("width", 2.0f); set ("air", 0.18f); set ("output", 0.0f);
            set ("scattack", 24.0f); set ("screlease", 600.0f); set ("scthreshold", 0.06f); set ("scration", 2.0f);
            set ("drygain", 0.7f); set ("wetgain", 1.35f); set ("drive", 0.0f);
            set ("pulsesync", 1.0f); set ("pulsediv", 2.0f); set ("pulserate", 0.25f);
            set ("eqlfreq", 35.0f); set ("eqlgain", 4.5f); set ("eqm1freq", 200.0f); set ("eqm1gain", 2.0f);
            set ("eqm1q", 0.6f); set ("eqm2freq", 800.0f); set ("eqm2gain", -1.8f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 4800.0f); set ("eqhgain", -6.0f);
            break;
        case 50: // Vocal Intimate
            set ("mode", 1.0f); set ("geom", 3.0f); set ("predelay", 14.0f); set ("decay", 1.6f); set ("size", 0.45f);
            set ("diffusion", 0.7f); set ("modrate", 1.3f); set ("moddepth", 0.25f); set ("mix", 0.25f);
            set ("lowcut", 170.0f); set ("highcut", 10500.0f); set ("ducking", 0.65f); set ("clean", 0.5f);
            set ("damp", 0.38f); set ("width", 1.05f); set ("air", 0.7f); set ("output", 0.8f);
            set ("scattack", 7.0f); set ("screlease", 110.0f); set ("scthreshold", 0.22f); set ("scration", 5.5f);
            set ("drygain", 1.08f); set ("wetgain", 0.88f); set ("drive", 0.0f);
            set ("eqlfreq", 170.0f); set ("eqlgain", -3.8f); set ("eqm1freq", 850.0f); set ("eqm1gain", 2.8f);
            set ("eqm1q", 1.15f); set ("eqm2freq", 3000.0f); set ("eqm2gain", 3.2f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10500.0f); set ("eqhgain", 5.5f);
            break;
        case 51: // Vocal Bright
            set ("mode", 1.0f); set ("geom", 3.0f); set ("predelay", 16.0f); set ("decay", 1.9f); set ("size", 0.5f);
            set ("diffusion", 0.75f); set ("modrate", 1.5f); set ("moddepth", 0.28f); set ("mix", 0.27f);
            set ("lowcut", 150.0f); set ("highcut", 12000.0f); set ("ducking", 0.55f); set ("clean", 0.45f);
            set ("damp", 0.3f); set ("width", 1.15f); set ("air", 0.9f); set ("output", 1.2f);
            set ("scattack", 6.0f); set ("screlease", 95.0f); set ("scthreshold", 0.24f); set ("scration", 6.0f);
            set ("drygain", 1.1f); set ("wetgain", 0.9f); set ("drive", 0.0f);
            set ("eqlfreq", 160.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 950.0f); set ("eqm1gain", 3.0f);
            set ("eqm1q", 1.2f); set ("eqm2freq", 3500.0f); set ("eqm2gain", 3.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 11500.0f); set ("eqhgain", 6.0f);
            break;
        case 52: // Vocal Dark
            set ("mode", 2.0f); set ("geom", 3.0f); set ("predelay", 28.0f); set ("decay", 4.0f); set ("size", 0.7f);
            set ("diffusion", 0.85f); set ("modrate", 0.85f); set ("moddepth", 0.38f); set ("mix", 0.34f);
            set ("lowcut", 130.0f); set ("highcut", 7000.0f); set ("ducking", 0.45f); set ("clean", 0.35f);
            set ("damp", 0.55f); set ("width", 1.0f); set ("air", 0.22f); set ("output", -0.5f);
            set ("scattack", 11.0f); set ("screlease", 200.0f); set ("scthreshold", 0.16f); set ("scration", 4.0f);
            set ("drygain", 0.95f); set ("wetgain", 1.0f); set ("drive", 0.05f);
            set ("eqlfreq", 140.0f); set ("eqlgain", 1.8f); set ("eqm1freq", 650.0f); set ("eqm1gain", 1.2f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2200.0f); set ("eqm2gain", -2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 6500.0f); set ("eqhgain", -3.5f);
            break;
        case 53: // Drum Tight
            set ("mode", 0.0f); set ("geom", 3.0f); set ("predelay", 5.0f); set ("decay", 0.55f); set ("size", 0.3f);
            set ("diffusion", 0.65f); set ("modrate", 2.2f); set ("moddepth", 0.18f); set ("mix", 0.38f);
            set ("lowcut", 100.0f); set ("highcut", 9000.0f); set ("ducking", 0.9f); set ("clean", 0.8f);
            set ("damp", 0.4f); set ("width", 1.05f); set ("air", 0.45f); set ("output", 0.0f);
            set ("scattack", 4.0f); set ("screlease", 80.0f); set ("scthreshold", 0.3f); set ("scration", 8.0f);
            set ("drygain", 1.0f); set ("wetgain", 0.95f); set ("drive", 0.1f);
            set ("eqlfreq", 90.0f); set ("eqlgain", -3.5f); set ("eqm1freq", 500.0f); set ("eqm1gain", 2.5f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 2200.0f); set ("eqm2gain", 3.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8000.0f); set ("eqhgain", 2.5f);
            break;
        case 54: // Guitar Plate
            set ("mode", 1.0f); set ("geom", 3.0f); set ("predelay", 10.0f); set ("decay", 2.0f); set ("size", 0.55f);
            set ("diffusion", 0.88f); set ("modrate", 1.6f); set ("moddepth", 0.32f); set ("mix", 0.36f);
            set ("lowcut", 110.0f); set ("highcut", 9500.0f); set ("ducking", 0.3f); set ("clean", 0.2f);
            set ("damp", 0.28f); set ("width", 1.25f); set ("air", 0.5f); set ("output", 0.0f);
            set ("scattack", 9.0f); set ("screlease", 150.0f); set ("scthreshold", 0.18f); set ("scration", 4.5f);
            set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.0f);
            set ("eqlfreq", 100.0f); set ("eqlgain", -2.0f); set ("eqm1freq", 450.0f); set ("eqm1gain", 1.8f);
            set ("eqm1q", 1.0f); set ("eqm2freq", 1800.0f); set ("eqm2gain", 2.2f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 9000.0f); set ("eqhgain", 3.0f);
            break;
        case 55: // Piano Space
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 45.0f); set ("decay", 9.0f); set ("size", 0.9f);
            set ("diffusion", 0.92f); set ("modrate", 0.35f); set ("moddepth", 0.4f); set ("mix", 0.45f);
            set ("lowcut", 70.0f); set ("highcut", 9500.0f); set ("ducking", 0.2f); set ("shimmer", 0.1f);
            set ("damp", 0.22f); set ("width", 1.6f); set ("air", 0.55f); set ("output", 0.5f);
            set ("scattack", 12.0f); set ("screlease", 220.0f); set ("scthreshold", 0.12f); set ("scration", 3.5f);
            set ("drygain", 1.0f); set ("wetgain", 1.05f); set ("drive", 0.0f);
            set ("eqlfreq", 80.0f); set ("eqlgain", 1.2f); set ("eqm1freq", 380.0f); set ("eqm1gain", 0.8f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 2400.0f); set ("eqm2gain", 2.0f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 10000.0f); set ("eqhgain", 3.5f);
            break;
        case 56: // Gated Punch
            set ("mode", 0.0f); set ("geom", 3.0f); set ("predelay", 8.0f); set ("decay", 0.5f); set ("size", 0.4f);
            set ("diffusion", 0.82f); set ("modrate", 1.0f); set ("moddepth", 0.22f); set ("mix", 0.65f);
            set ("lowcut", 90.0f); set ("highcut", 8500.0f); set ("ducking", 0.92f); set ("clean", 0.95f);
            set ("damp", 0.32f); set ("width", 1.2f); set ("air", 0.4f); set ("output", 0.0f);
            set ("scattack", 3.0f); set ("screlease", 70.0f); set ("scthreshold", 0.28f); set ("scration", 9.0f);
            set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.15f);
            set ("eqlfreq", 80.0f); set ("eqlgain", -4.0f); set ("eqm1freq", 400.0f); set ("eqm1gain", 2.8f);
            set ("eqm1q", 0.9f); set ("eqm2freq", 1600.0f); set ("eqm2gain", 2.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7500.0f); set ("eqhgain", 2.0f);
            break;
        case 57: // Infinite Shimmer
            set ("mode", 4.0f); set ("geom", 3.0f); set ("predelay", 80.0f); set ("decay", 50.0f); set ("size", 1.0f);
            set ("diffusion", 0.98f); set ("modrate", 0.12f); set ("moddepth", 0.75f); set ("mix", 0.6f);
            set ("lowcut", 40.0f); set ("highcut", 7500.0f); set ("ducking", 0.06f); set ("shimmer", 0.75f);
            set ("pulse", 0.05f); set ("clean", 0.0f); set ("damp", 0.12f); set ("width", 1.8f); set ("air", 0.35f); set ("output", 0.0f);
            set ("scattack", 18.0f); set ("screlease", 400.0f); set ("scthreshold", 0.1f); set ("scration", 2.5f);
            set ("drygain", 0.9f); set ("wetgain", 1.2f); set ("drive", 0.0f);
            set ("eqlfreq", 45.0f); set ("eqlgain", 3.0f); set ("eqm1freq", 250.0f); set ("eqm1gain", 1.5f);
            set ("eqm1q", 0.65f); set ("eqm2freq", 1000.0f); set ("eqm2gain", -1.2f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 7000.0f); set ("eqhgain", -2.0f);
            break;
        case 58: // Master Hall
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 50.0f); set ("decay", 12.0f); set ("size", 0.85f);
            set ("diffusion", 0.9f); set ("modrate", 0.45f); set ("moddepth", 0.45f); set ("mix", 0.5f);
            set ("lowcut", 60.0f); set ("highcut", 9000.0f); set ("ducking", 0.25f); set ("shimmer", 0.12f);
            set ("pulse", 0.0f); set ("clean", 0.1f); set ("damp", 0.25f); set ("width", 1.4f); set ("air", 0.45f); set ("output", 0.0f);
            set ("scattack", 10.0f); set ("screlease", 200.0f); set ("scthreshold", 0.15f); set ("scration", 4.0f);
            set ("drygain", 1.0f); set ("wetgain", 1.0f); set ("drive", 0.0f);
            set ("eqlfreq", 60.0f); set ("eqlgain", 1.5f); set ("eqm1freq", 400.0f); set ("eqm1gain", 1.0f);
            set ("eqm1q", 0.85f); set ("eqm2freq", 1500.0f); set ("eqm2gain", 1.5f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8500.0f); set ("eqhgain", 2.0f);
            break;
        case 59: // Cinematic Grand
            set ("mode", 3.0f); set ("geom", 3.0f); set ("predelay", 55.0f); set ("decay", 14.0f); set ("size", 0.88f);
            set ("diffusion", 0.91f); set ("modrate", 0.4f); set ("moddepth", 0.48f); set ("mix", 0.52f);
            set ("lowcut", 55.0f); set ("highcut", 8800.0f); set ("ducking", 0.22f); set ("shimmer", 0.15f);
            set ("pulse", 0.0f); set ("clean", 0.08f); set ("damp", 0.23f); set ("width", 1.45f); set ("air", 0.48f); set ("output", 0.5f);
            set ("scattack", 11.0f); set ("screlease", 210.0f); set ("scthreshold", 0.14f); set ("scration", 4.2f);
            set ("drygain", 1.0f); set ("wetgain", 1.02f); set ("drive", 0.02f);
            set ("eqlfreq", 55.0f); set ("eqlgain", 1.8f); set ("eqm1freq", 380.0f); set ("eqm1gain", 1.1f);
            set ("eqm1q", 0.8f); set ("eqm2freq", 1600.0f); set ("eqm2gain", 1.6f); set ("eqm2q", 1.0f);
            set ("eqhfreq", 8800.0f); set ("eqhgain", 2.2f);
            break;

        default:
            break;
    }

    updateModeButtons();
    repaint();
}

void ReverbXAudioProcessorEditor::applyEQPreset (int index)
{
    eqDisplay.applyPreset (index);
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
    bgPhase += 0.018f;
    if (bgPhase > 6.2831853f) bgPhase -= 6.2831853f;
    updateModeButtons();

    // sidechain gain reduction readout
    auto* proc = dynamic_cast<ReverbXAudioProcessor*> (getAudioProcessor());
    const float gr = (proc != nullptr) ? proc->getSCGainReduction() : 1.0f;
    const float grDb = 20.0f * std::log10 (juce::jmax (1e-6f, gr));
    scGRLabel.setText ("SC GR: " + juce::String (grDb, 1) + " dB", juce::dontSendNotification);

    // shape button active state
    if (auto* raw = apvts.getRawParameterValue ("geom"))
    {
        const int sh = (int) raw->load();
        for (int i = 0; i < 4; ++i)
            shapeButtons[(size_t) i].setToggleState (i == sh, juce::dontSendNotification);
    }
    if (lowCurve != nullptr) lowCurve->repaint();
    if (highCurve != nullptr) highCurve->repaint();
    cubeMixer.repaint();
    eqDisplay.repaint();
    wave.repaint();
    repaint();
}

void ReverbXAudioProcessorEditor::paint (juce::Graphics& g)
{
    // deep cinematic background
    g.fillAll (ReverbXLookAndFeel::background());

    // animated nebula glows
    const float t = bgPhase;
    const float w = (float) getWidth();
    const float h = (float) getHeight();
    {
        const float cx = w * (0.22f + 0.06f * std::sin (t * 0.7f));
        const float cy = h * (0.28f + 0.05f * std::cos (t * 0.5f));
        juce::ColourGradient ng (ReverbXLookAndFeel::magenta().withAlpha (0.18f), cx, cy,
                                juce::Colours::transparentBlack, cx + 380.0f, cy, true);
        g.setGradientFill (ng);
        g.fillEllipse (cx - 380.0f, cy - 380.0f, 760.0f, 760.0f);
    }
    {
        const float cx = w * (0.78f + 0.05f * std::cos (t * 0.6f));
        const float cy = h * (0.62f + 0.04f * std::sin (t * 0.8f));
        juce::ColourGradient ng (ReverbXLookAndFeel::cyan().withAlpha (0.15f), cx, cy,
                                juce::Colours::transparentBlack, cx + 420.0f, cy, true);
        g.setGradientFill (ng);
        g.fillEllipse (cx - 400.0f, cy - 400.0f, 800.0f, 800.0f);
    }
    {
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;
        juce::ColourGradient ng (ReverbXLookAndFeel::gold().withAlpha (0.08f), cx, cy,
                                juce::Colours::transparentBlack, cx + 320.0f, cy, true);
        g.setGradientFill (ng);
        g.fillEllipse (cx - 300.0f, cy - 300.0f, 600.0f, 600.0f);
    }

    // subtle starfield
    {
        juce::Random rng (12345);
        for (int i = 0; i < 90; ++i)
        {
            const float sx = rng.nextFloat() * w;
            const float sy = rng.nextFloat() * h;
            const float tw = 0.4f + 0.6f * (0.5f + 0.5f * std::sin (t * 1.3f + (float) i * 0.7f));
            const float sz = 0.8f + rng.nextFloat() * 1.6f;
            const juce::Colour sc = (i % 6 == 0) ? ReverbXLookAndFeel::cyan()
                                 : (i % 6 == 1) ? ReverbXLookAndFeel::magenta()
                                 : (i % 6 == 2) ? ReverbXLookAndFeel::amber()
                                 : (i % 6 == 3) ? ReverbXLookAndFeel::teal()
                                 : (i % 6 == 4) ? ReverbXLookAndFeel::gold()
                                                 : ReverbXLookAndFeel::violet();
            g.setColour (sc.withAlpha (0.35f * tw));
            g.fillEllipse (sx, sy, sz, sz);
        }
    }

    // main panel
    auto panel = getLocalBounds().toFloat().reduced (10.0f);
    g.setGradientFill (juce::ColourGradient (ReverbXLookAndFeel::panel().brighter (0.18f), panel.getTopLeft(),
                                             ReverbXLookAndFeel::background().brighter (0.04f), panel.getBottomRight(), false));
    g.fillRoundedRectangle (panel, 20.0f);

    // inner glow
    {
        juce::ColourGradient inner (ReverbXLookAndFeel::accent().withAlpha (0.08f), panel.getCentreX(), panel.getY(),
                                   juce::Colours::transparentBlack, panel.getCentreX(), panel.getBottom(), false);
        g.setGradientFill (inner);
        g.fillRoundedRectangle (panel.reduced (1.0f), 19.0f);
    }

    // glow border (purple -> blue)
    {
        juce::ColourGradient border (ReverbXLookAndFeel::accent().withAlpha (0.45f), panel.getTopLeft(),
                                    ReverbXLookAndFeel::accent2().withAlpha (0.45f), panel.getBottomRight(), false);
        g.setGradientFill (border);
        g.drawRoundedRectangle (panel.reduced (0.5f), 20.0f, 1.4f);
    }

    // top separator
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine (62, 24.0f, w - 24.0f);

    // subtitle
    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("DEEP CINEMATIC REVERB  \u2022  MUSART  \u2022  PURPLE SERIES",
                juce::Rectangle<int> (0, 44, (int) w, 14), juce::Justification::centred, false);

    // vignette
    {
        juce::ColourGradient vig (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f,
                                 juce::Colours::black.withAlpha (0.35f), 0.0f, 0.0f, true);
        g.setGradientFill (vig);
        g.fillAll();
    }
}

void ReverbXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20, 12);

    // header
    auto header = area.removeFromTop (52);
    presetCaption.setBounds (header.removeFromLeft (70).withSizeKeepingCentre (70, 16));
    presetBox.setBounds (header.removeFromLeft (210).withSizeKeepingCentre (210, 30));
    scGRLabel.setBounds (header.removeFromRight (120).withSizeKeepingCentre (120, 16));
    bypassButton.setBounds (header.removeFromRight (110).withSizeKeepingCentre (110, 30));
    logo.setBounds (header.reduced (10, 0));

    area.removeFromTop (6);

    // wave display
    wave.setBounds (area.removeFromTop (140));
    area.removeFromTop (8);

    // mode pills
    auto pillRow = area.removeFromTop (36);
    const int pillWidth = 150;
    const int pillGap = 8;
    const int totalWidth = 5 * pillWidth + 4 * pillGap;
    const int pillStartX = pillRow.getCentreX() - totalWidth / 2;
    for (int i = 0; i < 5; ++i)
        modeButtons[(size_t) i].setBounds (pillStartX + i * (pillWidth + pillGap),
                                           pillRow.getY(), pillWidth, 36);

    area.removeFromTop (10);

    // middle: left params, centre cube, right params
    auto middle = area.removeFromTop (230);
    auto leftCol = middle.removeFromLeft (320);
    auto rightCol = middle.removeFromRight (320);
    auto centre = middle;

    const int rowGap = 10;
    auto placeColumn = [] (juce::Rectangle<int> column, Capsule& a, Capsule& b,
                           Capsule& c, Capsule& d)
    {
        const int h = kCapsuleHeight;
        a.slider.setBounds (column.removeFromTop (h));
        column.removeFromTop (rowGap);
        b.slider.setBounds (column.removeFromTop (h));
        column.removeFromTop (rowGap);
        c.slider.setBounds (column.removeFromTop (h));
        column.removeFromTop (rowGap);
        d.slider.setBounds (column.removeFromTop (h));
    };

    placeColumn (leftCol, preDelay, decay, size, damp);
    placeColumn (rightCol, diffusion, modRate, modDepth, width);

    cubeMixer.setBounds (centre.withSizeKeepingCentre (200, 200).translated (0, -4));

    auto shapeRow = cubeMixer.getBounds().withY (cubeMixer.getBottom() + 4).withHeight (22);
    const int sw = 58, sg = 6;
    const int stotal = 4 * sw + 3 * sg;
    int sx = shapeRow.getCentreX() - stotal / 2;
    for (int i = 0; i < 4; ++i)
    {
        shapeButtons[(size_t) i].setBounds (sx + i * (sw + sg), shapeRow.getY(), sw, 22);
    }

    area.removeFromTop (8);

    // Shape selector row (below cube area, spans centre)
    // (handled in middle; place buttons under cube)

    // Freq cut range (central rectangular fader)
    freqCut.setBounds (area.removeFromTop (26));
    area.removeFromTop (6);

    // EQ display
    eqDisplay.setBounds (area.removeFromTop (160));
    area.removeFromTop (6);

    // EQ preset row + sync/division
    auto eqPresetRow = area.removeFromTop (30);
    eqCaption.setBounds (eqPresetRow.removeFromLeft (90).withSizeKeepingCentre (90, 16));
    eqPresetBox.setBounds (eqPresetRow.removeFromLeft (190).withSizeKeepingCentre (190, 26));
    eqPresetRow.removeFromLeft (12);
    // (sidechain sync/division moved into sidechain group)

    area.removeFromTop (6);

    // tone curves + ducking
    auto bottom = area.removeFromTop (80);
    if (lowCurve != nullptr)
        lowCurve->setBounds (bottom.removeFromLeft (260));
    bottom.removeFromLeft (12);
    if (highCurve != nullptr)
        highCurve->setBounds (bottom.removeFromRight (260));
    ducking.slider.setBounds (bottom.withSizeKeepingCentre (juce::jmin (260, bottom.getWidth()), kCapsuleHeight));

    area.removeFromTop (6);

    // sidechain group box (all sidechain-related controls together)
    {
        const int boxH = 30 + 2 * (kCapsuleHeight + 6) + 6;
        auto boxArea = area.removeFromTop (boxH);
        sidechainGroup.setBounds (boxArea);
        auto inner = boxArea.reduced (12, 26);

        // row 1: pulse, pulse rate, attack, release
        auto r1 = inner.removeFromTop (kCapsuleHeight);
        inner.removeFromTop (6);
        const int cnt1 = 4;
        const int gap = 6;
        const int cell1 = (r1.getWidth() - (cnt1 - 1) * gap) / cnt1;
        Capsule* arr1[cnt1] = { &pulse, &pulseRate, &scAttack, &scRelease };
        for (int i = 0; i < cnt1; ++i)
            arr1[i]->slider.setBounds (r1.getX() + i * (cell1 + gap), r1.getY(), cell1, kCapsuleHeight);

        // row 2: threshold, ratio, sync toggle, division combo
        auto r2 = inner.removeFromTop (kCapsuleHeight);
        const int g2 = 6;
        int x = r2.getX();
        const int wCap = (r2.getWidth() - 70 - 90 - 3 * g2) / 2;
        scThreshold.slider.setBounds (x, r2.getY(), wCap, kCapsuleHeight); x += wCap + g2;
        scRatio.slider.setBounds (x, r2.getY(), wCap, kCapsuleHeight); x += wCap + g2;
        pulseSyncButton.setBounds (x, r2.getY(), 70, kCapsuleHeight); x += 70 + g2;
        pulseDivBox.setBounds (x, r2.getY(), 90, kCapsuleHeight);
    }
    area.removeFromTop (6);

    // dry / wet / drive row
    {
        auto dwRow = area.removeFromTop (kCapsuleHeight);
        const int cnt = 3;
        const int gap = 6;
        const int cell = (dwRow.getWidth() - (cnt - 1) * gap) / cnt;
        Capsule* arr[cnt] = { &dry, &wet, &drive };
        for (int i = 0; i < cnt; ++i)
            arr[i]->slider.setBounds (dwRow.getX() + i * (cell + gap), dwRow.getY(), cell, kCapsuleHeight);
    }
    area.removeFromTop (6);

    // last row: shimmer, clean, air, output
    auto lastRow = area.removeFromTop (kCapsuleHeight);
    const int count = 4;
    const int gap = 6;
    const int cellWidth = (lastRow.getWidth() - (count - 1) * gap) / count;

    Capsule* extras[count] = { &shimmer, &clean, &air, &output };
    for (int i = 0; i < count; ++i)
    {
        extras[i]->slider.setBounds (lastRow.getX() + i * (cellWidth + gap), lastRow.getY(),
                                     cellWidth, kCapsuleHeight);
    }

    particles.setBounds (getLocalBounds());
}
