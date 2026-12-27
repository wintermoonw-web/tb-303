#include "PluginEditor.h"

namespace
{
    const juce::Colour panelTop    (0xffa9acb0);
    const juce::Colour panelBottom (0xff7f8287);
    const juce::Colour ink         (0xff111214);
}

// Объёмная металлическая ручка: тень, рифлёный обод, выпуклая крышка, блик
void TB303LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float startAngle, float endAngle,
                                         juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (10.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX(), cy = bounds.getCentreY();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    auto circle = [cx, cy] (float radius)
    {
        return juce::Rectangle<float> (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    };

    g.setColour (ink);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const float sx = std::sin (a), sy = -std::cos (a);
        g.drawLine (cx + sx * (r + 3.0f), cy + sy * (r + 3.0f),
                    cx + sx * (r + 7.0f), cy + sy * (r + 7.0f), 1.0f);
    }

    // Мягкая тень вниз и вправо
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.11f));
        g.fillEllipse (circle (r + (float) i * 0.6f).translated (2.0f, 4.0f));
    }

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f4f6), cx - r, cy - r,
                                             juce::Colour (0xff3f4348), cx + r, cy + r, false));
    g.fillEllipse (circle (r));

    // Рифление обода вращается вместе с ручкой
    for (int i = 0; i < 36; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 36.0f;
        const float sx = std::sin (a), sy = -std::cos (a);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawLine (cx + sx * r * 0.82f, cy + sy * r * 0.82f, cx + sx * r * 0.98f, cy + sy * r * 0.98f, 1.0f);
    }

    const float cap = r * 0.76f;
    juce::ColourGradient metal (juce::Colour (0xff80858c), cx - cap, cy - cap,
                                juce::Colour (0xffe9ecef), cx + cap, cy + cap, false);
    metal.addColour (0.35, juce::Colour (0xfffafbfc));
    metal.addColour (0.65, juce::Colour (0xffa4a9b0));
    g.setGradientFill (metal);
    g.fillEllipse (circle (cap));

    // Круговая шлифовка металла и блик
    g.setColour (juce::Colours::black.withAlpha (0.07f));
    for (float ring = cap * 0.25f; ring < cap; ring += 2.0f)
        g.drawEllipse (circle (ring), 0.6f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillEllipse (cx - cap * 0.6f, cy - cap * 0.72f, cap * 0.7f, cap * 0.35f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawEllipse (circle (cap), 0.8f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -cap + 1.0f, 3.0f, cap * 0.6f, 1.5f);
    g.setColour (ink);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
}

TB303AudioProcessorEditor::TB303AudioProcessorEditor (TB303AudioProcessor& p)
    : AudioProcessorEditor (&p), owner (p)
{
    setLookAndFeel (&lookAndFeel);

    setupKnob (cutoff, "cutoff", "CUT OFF FREQ");
    setupKnob (reso, "reso", "RESONANCE");
    setupKnob (envmod, "envmod", "ENV MOD");
    setupKnob (decay, "decay", "DECAY");
    setupKnob (accent, "accent", "ACCENT");
    setupKnob (slide, "slide", "SLIDE");
    setupKnob (overdrive, "overdrive", "OVERDRIVE");
    setupKnob (hipass, "hipass", "HIPASS");
    setupKnob (distortion, "distortion", "DISTORTION");
    setupKnob (disttone, "disttone", "DIST TONE");
    setupKnob (srate, "srate", "SAMPLE RATE");
    setupKnob (delaydiv, "delaydiv", "TIME");
    setupKnob (delayfb, "delayfb", "FEEDBACK");
    setupKnob (delaytone, "delaytone", "TONE");
    setupKnob (delaymix, "delaymix", "MIX");
    setupKnob (volume, "volume", "VOLUME");

    waveBox.addItem ("SAW", 1);
    waveBox.addItem ("SQUARE", 2);
    addAndMakeVisible (waveBox);
    waveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        owner.apvts, "wave", waveBox);

    setSize (600, 404);
}

TB303AudioProcessorEditor::~TB303AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void TB303AudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 14);
    k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k.slider.setMouseDragSensitivity (220);
    k.slider.setColour (juce::Slider::textBoxTextColourId, ink);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, ink);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        owner.apvts, paramId, k.slider);
    k.slider.lookAndFeelChanged();
}

void TB303AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (panelTop, 0.0f, 0.0f, panelBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (ink);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("Acidline To Be 303", 18, 10, 320, 30, juce::Justification::left);
    g.fillRect (0, 48, getWidth(), 3);

    auto section = [&g] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (ink.withAlpha (0.45f));
        g.drawRoundedRectangle (r.toFloat().reduced (2.0f), 6.0f, 1.0f);
        g.setColour (ink);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, r.getX() + 10, r.getY() + 4, 200, 14, juce::Justification::left);
    };

    section (synthPanel, {});
    section (drivePanel, "DRIVE");
    section (delayPanel, "DELAY / OUT");
}

void TB303AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (8);
    area.removeFromTop (48);
    waveBox.setBounds (getWidth() - 118, 12, 100, 26);

    const int rowH = area.getHeight() / 3;
    synthPanel = area.removeFromTop (rowH);
    drivePanel = area.removeFromTop (rowH);
    delayPanel = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<Knob*> knobs)
    {
        row.removeFromTop (16);
        const int w = row.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
        {
            auto col = row.removeFromLeft (w);
            k->label.setBounds (col.removeFromTop (14));
            k->slider.setBounds (col.reduced (0, 1));
        }
    };

    layoutRow (synthPanel, { &cutoff, &reso, &envmod, &decay, &accent, &slide });
    layoutRow (drivePanel, { &overdrive, &hipass, &distortion, &disttone, &srate });
    layoutRow (delayPanel, { &delaydiv, &delayfb, &delaytone, &delaymix, &volume });
}
