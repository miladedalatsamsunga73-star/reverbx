#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>

namespace
{
constexpr int kWidth = 1240;
constexpr int kHeight = 880;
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

void CubeMixer::timerCallback()
{
    phase += 0.03f;
    if (phase > 6.2831853f) phase -= 6.2831853f;
    rotY += 0.008f;
    if (rotY > 6.2831853f) rotY -= 6.2831853f;
    repaint();
}

void CubeMixer::mouseDown (const juce::MouseEvent& e)
{
    dragStartY = (float) e.y;
    dragStartMix = mixValue();
}

void CubeMixer::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = dragStartY - (float) e.y;
    const float newMix = juce::jlimit (0.0f, 1.0f, dragStartMix + dy / 100.0f);
    setMix (newMix);
    repaint();
}

void CubeMixer::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d)
{
    const float newMix = juce::jlimit (0.0f, 1.0f, mixValue() + d.deltaY * 0.1f);
    setMix (newMix);
    repaint();
}

void CubeMixer::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.72f;
    const float half = size * 0.5f;

    // Rotation angles
    const float ax = 0.4f + 0.1f * std::sin (phase * 0.5f);
    const float ay = rotY;
    const float cosX = std::cos (ax), sinX = std::sin (ax);
    const float cosY = std::cos (ay), sinY = std::sin (ay);

    auto rotate = [&] (float x, float y, float z) -> juce::Point<float>
    {
        // Rotate around X
        float y1 = y * cosX - z * sinX;
        float z1 = y * sinX + z * cosX;
        // Rotate around Y
        float x2 = x * cosY + z1 * sinY;
        float z2 = -x * sinY + z1 * cosY;
        // Perspective projection
        const float persp = 2.5f;
        const float scale = persp / (persp + z2 * 0.003f);
        return juce::Point<float> (cx + x2 * scale, cy + y1 * scale);
    };

    // Cube vertices (centered at origin)
    const float v[8][3] = {
        {-half, -half, -half}, {half, -half, -half}, {half, half, -half}, {-half, half, -half},
        {-half, -half,  half}, {half, -half,  half}, {half, half,  half}, {-half, half,  half}
    };

    juce::Point<float> p[8];
    for (int i = 0; i < 8; ++i)
        p[i] = rotate (v[i][0], v[i][1], v[i][2]);

    // Face definitions (indices into vertices)
    const int faces[6][4] = {
        {0, 1, 2, 3}, // back
        {4, 5, 6, 7}, // front
        {0, 4, 7, 3}, // left
        {1, 5, 6, 2}, // right
        {0, 1, 5, 4}, // bottom
        {3, 2, 6, 7}  // top
    };

    // Calculate face depths for sorting
    float depths[6];
    for (int f = 0; f < 6; ++f)
    {
        float z = 0;
        for (int i = 0; i < 4; ++i)
        {
            int idx = faces[f][i];
            // approximate z from original vertex
            float zv = v[idx][2];
            // apply rotation z
            float yv = v[idx][1];
            float z1 = yv * sinX + zv * cosX;  // after X rotation... approximate
            z += z1;
        }
        depths[f] = z / 4.0f;
    }

    // Sort faces by depth (back to front)
    int order[6] = {0, 1, 2, 3, 4, 5};
    std::sort (order, order + 6, [&] (int a, int b) { return depths[a] < depths[b]; });

    const float level = mixValue();
    const float liquidLevel = level;

    for (int fi = 0; fi < 6; ++fi)
    {
        int f = order[fi];
        const bool isFront = (f == 1);

        // Build path for face
        juce::Path facePath;
        facePath.startNewSubPath (p[faces[f][0]]);
        for (int i = 1; i < 4; ++i)
            facePath.lineTo (p[faces[f][i]]);
        facePath.closeSubPath();

        if (isFront)
        {
            // Draw liquid inside the front face
            {
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (facePath);

                auto fb = facePath.getBounds();
                const float liqTop = fb.getBottom() - fb.getHeight() * liquidLevel;

                // Liquid body
                juce::Path liq;
                liq.startNewSubPath (fb.getX(), fb.getBottom());
                const int steps = 20;
                for (int i = 0; i <= steps; ++i)
                {
                    const float t = (float) i / (float) steps;
                    const float x = fb.getX() + t * fb.getWidth();
                    const float wave = std::sin (t * 6.2831853f * 2.0f + phase) * 4.0f
                                     + std::sin (t * 6.2831853f * 3.7f + phase * 1.3f) * 2.0f;
                    const float y = liqTop + wave;
                    liq.lineTo (x, y);
                }
                liq.lineTo (fb.getRight(), fb.getBottom());
                liq.closeSubPath();

                g.setGradientFill (juce::ColourGradient (ReverbXLookAndFeel::accentSoft().withAlpha (0.9f), fb.getCentreX(), liqTop,
                                                         ReverbXLookAndFeel::accent().withAlpha (0.6f), fb.getCentreX(), fb.getBottom(), false));
                g.fillPath (liq);

                // Bubbles
                for (int i = 0; i < 8; ++i)
                {
                    const float a = phase * 0.7f + (float) i * 0.45f;
                    const float bx = fb.getCentreX() + std::sin (a * 1.3f) * fb.getWidth() * 0.3f;
                    const float by = liqTop + 4.0f + std::fmod (phase * 20.0f + (float) i * 13.0f, fb.getHeight() * liquidLevel + 4.0f);
                    const float br = 1.5f + 1.5f * (0.5f + 0.5f * std::sin (a));
                    g.setColour (ReverbXLookAndFeel::accentSoft().withAlpha (0.6f));
                    g.fillEllipse (bx - br, by - br, br * 2.0f, br * 2.0f);
                }

                // Surface highlight
                juce::Path surf;
                for (int i = 0; i <= steps; ++i)
                {
                    const float t = (float) i / (float) steps;
                    const float x = fb.getX() + t * fb.getWidth();
                    const float wave = std::sin (t * 6.2831853f * 2.0f + phase) * 4.0f
                                     + std::sin (t * 6.2831853f * 3.7f + phase * 1.3f) * 2.0f;
                    const float y = liqTop + wave;
                    if (i == 0) surf.startNewSubPath (x, y);
                    else surf.lineTo (x, y);
                }
                g.setColour (ReverbXLookAndFeel::accentSoft().withAlpha (0.9f));
                g.strokePath (surf, juce::PathStrokeType (1.5f));
            }

            // Front face glass overlay
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillPath (facePath);
            g.setColour (ReverbXLookAndFeel::accent().withAlpha (0.4f));
            g.strokePath (facePath, juce::PathStrokeType (1.2f));
        }
        else
        {
            // Back/side faces: darker
            g.setColour (ReverbXLookAndFeel::panel().withAlpha (0.6f));
            g.fillPath (facePath);
            g.setColour (ReverbXLookAndFeel::glass().withAlpha (0.3f));
            g.strokePath (facePath, juce::PathStrokeType (0.8f));
        }
    }

    // Edges (wireframe highlight)
    const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    for (int e = 0; e < 12; ++e)
    {
        g.setColour (ReverbXLookAndFeel::accentSoft().withAlpha (0.5f));
        g.drawLine (p[edges[e][0]].x, p[edges[e][0]].y,
                   p[edges[e][1]].x, p[edges[e][1]].y, 1.0f);
    }

    // Labels
    g.setColour (ReverbXLookAndFeel::text());
    g.setFont (juce::Font (juce::FontOptions (16.0f, juce::Font::bold)));
    g.drawText ("MIX", bounds.toNearestInt(), juce::Justification::centredTop, false);

    g.setColour (ReverbXLookAndFeel::accentSoft());
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.drawText (juce::String (juce::roundToInt (level * 100.0f)) + "%",
                bounds.toNearestInt().translated (0, 8), juce::Justification::centred, false);

    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
    g.drawText ("drag up/down", bounds.toNearestInt().removeFromBottom (14),
                juce::Justification::centred, false);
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
    auto b = getLocalBounds().toFloat().reduced (8.0f, 26.0f);
    const float t = juce::jlimit (0.0f, 1.0f, (x - b.getX()) / b.getWidth());
    return 20.0f * std::pow (1000.0f, t);
}

float EQDisplay::yToGain (float y) const
{
    auto b = getLocalBounds().toFloat().reduced (8.0f, 26.0f);
    const float t = juce::jlimit (0.0f, 1.0f, (b.getBottom() - y) / b.getHeight());
    return -12.0f + t * 24.0f;
}

float EQDisplay::freqToX (float freq) const
{
    auto b = getLocalBounds().toFloat().reduced (8.0f, 26.0f);
    const float t = std::log (freq / 20.0f) / std::log (1000.0f);
    return b.getX() + juce::jlimit (0.0f, 1.0f, t) * b.getWidth();
}

float EQDisplay::gainToY (float gain) const
{
    auto b = getLocalBounds().toFloat().reduced (8.0f, 26.0f);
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
    draggingNode = hitNode ((float) e.x, (float) e.y);
}

void EQDisplay::mouseDrag (const juce::MouseEvent& e)
{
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
        default:
            break;
    }
    repaint();
}

void EQDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (ReverbXLookAndFeel::glass().brighter (0.03f));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    auto plot = bounds.reduced (8.0f, 26.0f);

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
        ReverbXLookAndFeel::accent2(),
        ReverbXLookAndFeel::accent(),
        ReverbXLookAndFeel::accentSoft(),
        ReverbXLookAndFeel::accent2().brighter (0.4f)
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

    // Title
    g.setColour (ReverbXLookAndFeel::dimText());
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText ("WET EQ  (drag nodes, dbl-click to reset)", bounds.removeFromTop (16).toNearestInt(),
                juce::Justification::centredLeft, false);
}

//==============================================================================
ReverbXAudioProcessorEditor::ReverbXAudioProcessorEditor (ReverbXAudioProcessor& p)
    : AudioProcessorEditor (&p), apvts (p.apvts),
      wave (p), cubeMixer (apvts), eqDisplay (apvts)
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
    presetCaption.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    addAndMakeVisible (presetCaption);

    presetBox.addItemList ({ "Init", "Cinematic Hall", "Deep Space", "Dark Plate",
                             "Vocal Room", "Shimmer Cloud", "Cathedral 20s",
                             "Epic Trailer", "Dark Ambient", "Vocal Plate",
                             "Drum Room", "Airy Hall", "Frozen Cave" }, 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this] { applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    bypassButton.setClickingTogglesState (true);
    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "bypass", bypassButton);

    addAndMakeVisible (wave);
    addAndMakeVisible (cubeMixer);
    addAndMakeVisible (eqDisplay);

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

    addCapsule (ducking, "ducking", "DUCKING");
    addCapsule (shimmer, "shimmer", "SHIMMER");
    addCapsule (pulse, "pulse", "SIDECHAIN");
    addCapsule (pulseRate, "pulserate", "SC RATE");
    addCapsule (clean, "clean", "CLEAN");
    addCapsule (air, "air", "AIR");
    addCapsule (output, "output", "OUTPUT");
    addCapsule (damp, "damp", "DAMP");
    addCapsule (width, "width", "WIDTH");

    // Pulse sync + division
    pulseSyncButton.setClickingTogglesState (true);
    pulseSyncButton.setColour (juce::TextButton::textColourOffId, ReverbXLookAndFeel::dimText());
    pulseSyncButton.setColour (juce::TextButton::textColourOnId, ReverbXLookAndFeel::text());
    addAndMakeVisible (pulseSyncButton);
    pulseSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        apvts, "pulsesync", pulseSyncButton);

    pulseDivBox.addItemList ({ "1/1", "1/2", "1/4", "1/8", "1/16" }, 1);
    pulseDivBox.setSelectedId (3, juce::dontSendNotification);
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
                               "Scoop Mids", "Mastering", "Dark / Warm", "Bright" }, 1);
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
        juce::ColourGradient ng (ReverbXLookAndFeel::accent().withAlpha (0.16f), cx, cy,
                                juce::Colours::transparentBlack, cx + 360.0f, cy, true);
        g.setGradientFill (ng);
        g.fillEllipse (cx - 360.0f, cy - 360.0f, 720.0f, 720.0f);
    }
    {
        const float cx = w * (0.78f + 0.05f * std::cos (t * 0.6f));
        const float cy = h * (0.62f + 0.04f * std::sin (t * 0.8f));
        juce::ColourGradient ng (ReverbXLookAndFeel::accent2().withAlpha (0.14f), cx, cy,
                                juce::Colours::transparentBlack, cx + 400.0f, cy, true);
        g.setGradientFill (ng);
        g.fillEllipse (cx - 400.0f, cy - 400.0f, 800.0f, 800.0f);
    }
    {
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;
        juce::ColourGradient ng (juce::Colour (0xffc084fc).withAlpha (0.07f), cx, cy,
                                juce::Colours::transparentBlack, cx + 300.0f, cy, true);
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
            const juce::Colour sc = (i % 3 == 0) ? ReverbXLookAndFeel::accentSoft()
                                 : (i % 3 == 1) ? ReverbXLookAndFeel::accent2().brighter (0.3f)
                                                 : juce::Colours::white;
            g.setColour (sc.withAlpha (0.35f * tw));
            g.fillEllipse (sx, sy, sz, sz);
        }
    }

    // main panel
    auto panel = getLocalBounds().toFloat().reduced (10.0f);
    g.setGradientFill (juce::ColourGradient (ReverbXLookAndFeel::panel().brighter (0.1f), panel.getTopLeft(),
                                             ReverbXLookAndFeel::background().brighter (0.02f), panel.getBottomRight(), false));
    g.fillRoundedRectangle (panel, 20.0f);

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
    bypassButton.setBounds (header.removeFromRight (110).withSizeKeepingCentre (110, 30));
    titleLabel.setBounds (header.reduced (10, 0));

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

    area.removeFromTop (8);

    // EQ display
    eqDisplay.setBounds (area.removeFromTop (160));
    area.removeFromTop (6);

    // EQ preset row + sync/division
    auto eqPresetRow = area.removeFromTop (30);
    eqCaption.setBounds (eqPresetRow.removeFromLeft (90).withSizeKeepingCentre (90, 16));
    eqPresetBox.setBounds (eqPresetRow.removeFromLeft (190).withSizeKeepingCentre (190, 26));
    eqPresetRow.removeFromLeft (12);
    pulseSyncButton.setBounds (eqPresetRow.removeFromLeft (70).withSizeKeepingCentre (70, 26));
    eqPresetRow.removeFromLeft (6);
    pulseDivBox.setBounds (eqPresetRow.removeFromLeft (90).withSizeKeepingCentre (90, 26));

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

    // last row: shimmer, sidechain, sc rate, clean, air, output
    auto lastRow = area.removeFromTop (kCapsuleHeight);
    const int count = 6;
    const int gap = 6;
    const int cellWidth = (lastRow.getWidth() - (count - 1) * gap) / count;

    Capsule* extras[count] = { &shimmer, &pulse, &pulseRate, &clean, &air, &output };
    for (int i = 0; i < count; ++i)
    {
        extras[i]->slider.setBounds (lastRow.getX() + i * (cellWidth + gap), lastRow.getY(),
                                     cellWidth, kCapsuleHeight);
    }
}
