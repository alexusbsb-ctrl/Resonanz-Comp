#include "PluginEditor.h"

namespace col {
    const juce::Colour bg1 (0xff0b1f17), bg2 (0xff12382a), liquid (0xff7dffb2), liquid2 (0xff3ee08f), text (0xffd8ffe9), warn (0xffff5a6e);
}

void LiquidLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    auto c = b.getCentre();
    juce::ColourGradient body (col::bg2.brighter (0.3f), c.x, c.y - r, col::bg1, c.x, c.y + r, false);
    g.setGradientFill (body); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    const float ang = a0 + pos * (a1 - a0);
    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, ang, true);
    g.setColour (col::bg1.darker()); g.strokePath (track, juce::PathStrokeType (5, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::liquid.withAlpha (0.25f)); g.strokePath (val, juce::PathStrokeType (11, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (col::liquid2, c.x - r, c.y, col::liquid, c.x + r, c.y, false));
    g.strokePath (val, juce::PathStrokeType (5, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path dot; dot.addEllipse (-3.5f, -r + 10, 7, 7);
    g.setColour (col::liquid); g.fillPath (dot, juce::AffineTransform::rotation (ang).translated (c));
}

ResonanzCompEditor::ResonanzCompEditor (ResonanzCompProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const char* ids[] = { "threshold", "ratio", "attack", "release", "knee", "drive", "makeup", "mix", "ceiling", "output" };
    const char* names[] = { "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "KNEE", "TUBE DRIVE", "MAKEUP", "MIX", "CEILING", "OUTPUT" };
    for (int i = 0; i < 10; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
        k.s.setColour (juce::Slider::textBoxTextColourId, col::text);
        k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.s.setLookAndFeel (&lnf);
        k.l.setText (names[i], juce::dontSendNotification);
        k.l.setJustificationType (juce::Justification::centred);
        k.l.setColour (juce::Label::textColourId, col::liquid);
        k.l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (k.s); addAndMakeVisible (k.l);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ids[i], k.s);
    }
    safety.addItemList ({ "Limiter", "Clipper" }, 1);
    safety.setColour (juce::ComboBox::backgroundColourId, col::bg1);
    safety.setColour (juce::ComboBox::textColourId, col::liquid);
    safety.setColour (juce::ComboBox::outlineColourId, col::liquid2);
    addAndMakeVisible (safety);
    safetyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "safety", safety);
    for (int i = 0; i < p.getNumPrograms(); ++i) presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.setColour (juce::ComboBox::backgroundColourId, col::bg1);
    presetBox.setColour (juce::ComboBox::textColourId, col::liquid);
    presetBox.setColour (juce::ComboBox::outlineColourId, col::liquid2);
    presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0) proc.setCurrentProgram (id - 1); };
    proc.onProgramChanged = [this]
    {
        juce::Component::SafePointer<ResonanzCompEditor> sp (this);
        juce::MessageManager::callAsync ([sp] { if (sp) sp->presetBox.setSelectedId (sp->proc.getCurrentProgram() + 1, juce::dontSendNotification); });
    };
    addAndMakeVisible (presetBox);
    setSize (820, 480);
    startTimerHz (30);
}

ResonanzCompEditor::~ResonanzCompEditor() { proc.onProgramChanged = nullptr; for (auto& k : knobs) k.s.setLookAndFeel (nullptr); }

void ResonanzCompEditor::timerCallback()
{
    gr = juce::jmax (proc.grMeter.load(), gr * 0.9f);
    out = juce::jmax (proc.outMeter.load(), out * 0.9f);
    clip = juce::jmax (proc.clipMeter.load(), clip * 0.85f);
    phase += 0.06f;
    repaint();
}

void ResonanzCompEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (col::bg2, 0, 0, col::bg1, 0, b.getHeight(), false));
    g.fillAll();

    // liquid wave in the background, moves with gain reduction
    juce::Path wave; const float base = b.getHeight() - 30 - gr * 4.0f;
    wave.startNewSubPath (0, b.getHeight());
    for (float x = 0; x <= b.getWidth(); x += 6)
        wave.lineTo (x, base + std::sin (x * 0.02f + phase) * 6 + std::sin (x * 0.047f - phase * 1.3f) * 4);
    wave.lineTo (b.getWidth(), b.getHeight()); wave.closeSubPath();
    g.setGradientFill (juce::ColourGradient (col::liquid.withAlpha (0.28f), 0, base, col::liquid2.withAlpha (0.03f), 0, b.getHeight(), false));
    g.fillPath (wave);

    g.setColour (col::liquid);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("RESONANZ COMP", 28, 18, 380, 36, juce::Justification::centredLeft);
    g.setColour (col::text.withAlpha (0.6f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("PHYSICAL MODELING OPTO COMPRESSOR", 30, 52, 400, 16, juce::Justification::centredLeft);

    // meters
    auto drawMeter = [&] (float x, const juce::String& name, float norm, juce::Colour c)
    {
        juce::Rectangle<float> r (x, 90, 18, 300);
        g.setColour (col::bg1.darker()); g.fillRoundedRectangle (r, 9);
        auto f = r.withTrimmedTop (r.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, norm)));
        g.setGradientFill (juce::ColourGradient (c, 0, r.getY(), col::liquid2, 0, r.getBottom(), false));
        g.fillRoundedRectangle (f, 9);
        g.setColour (col::text.withAlpha (0.7f)); g.setFont (juce::FontOptions (10.0f));
        g.drawText (name, (int) x - 15, 395, 48, 14, juce::Justification::centred);
    };
    drawMeter (730, "GR", gr / 24.0f, col::liquid);
    drawMeter (770, "OUT", out, col::liquid);

    g.setColour (clip > 0.1f ? col::warn : col::bg1.darker());
    g.fillEllipse (600, 30, 12, 12);
    g.setColour (col::text.withAlpha (0.7f));
    g.drawText ("SAFETY", 618, 28, 60, 16, juce::Justification::centredLeft);
}

void ResonanzCompEditor::resized()
{
    const int kw = 130, kh = 150, x0 = 30, y0 = 90;
    for (int i = 0; i < 10; ++i)
    {
        const int col = i % 5, row = i / 5;
        auto r = juce::Rectangle<int> (x0 + col * kw, y0 + row * (kh + 10), kw, kh);
        knobs[(size_t) i].l.setBounds (r.removeFromTop (18));
        knobs[(size_t) i].s.setBounds (r);
    }
    safety.setBounds (680, 26, 110, 22);
    presetBox.setBounds (420, 26, 160, 22);
}
