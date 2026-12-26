#include "PluginEditor.h"

TB303AudioProcessorEditor::TB303AudioProcessorEditor (TB303AudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setupKnob (cutoff, "cutoff", "Cutoff");
    setupKnob (reso, "reso", "Resonance");
    setupKnob (envmod, "envmod", "Env Mod");
    setupKnob (decay, "decay", "Decay");
    setupKnob (accent, "accent", "Accent");
    setupKnob (slide, "slide", "Slide");
    setupKnob (overdrive, "overdrive", "Overdrive");
    setupKnob (distortion, "distortion", "Distortion");
    setupKnob (disttone, "disttone", "Dist Tone");
    setupKnob (delaytime, "delaytime", "Delay Time");
    setupKnob (delayfb, "delayfb", "Feedback");
    setupKnob (delaytone, "delaytone", "Delay Tone");
    setupKnob (delaymix, "delaymix", "Delay Mix");
    setupKnob (volume, "volume", "Volume");

    waveBox.addItem ("Saw", 1);
    waveBox.addItem ("Square", 2);
    addAndMakeVisible (waveBox);
    waveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "wave", waveBox);

    setSize (800, 440);
}

void TB303AudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, paramId, k.slider);
}

void TB303AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff2b2b2b));
    g.setColour (juce::Colour (0xffe0e0e0));
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("TB303 SYNTH", 10, 8, 300, 28, juce::Justification::left);
}

void TB303AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (40);

    waveBox.setBounds (10, 12, 100, 24);
    waveBox.setTopLeftPosition (getWidth() - 120, 12);

    // Три ряда ручек: синтезатор, драйв, дилей с громкостью
    const int rowH = area.getHeight() / 3;
    auto row1 = area.removeFromTop (rowH);
    auto row2 = area.removeFromTop (rowH);
    auto row3 = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<Knob*> knobs)
    {
        const int w = row.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
        {
            auto col = row.removeFromLeft (w);
            k->label.setBounds (col.removeFromTop (20));
            k->slider.setBounds (col);
        }
    };

    layoutRow (row1, { &cutoff, &reso, &envmod, &decay, &accent, &slide });
    layoutRow (row2, { &overdrive, &distortion, &disttone });
    layoutRow (row3, { &delaytime, &delayfb, &delaytone, &delaymix, &volume });
}
