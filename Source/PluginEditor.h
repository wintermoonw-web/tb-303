#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class TB303LookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
};

class TB303AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit TB303AudioProcessorEditor (TB303AudioProcessor&);
    ~TB303AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    TB303AudioProcessor& owner;
    TB303LookAndFeel lookAndFeel;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    Knob cutoff, reso, envmod, decay, accent, slide;
    Knob overdrive, hipass, distortion, disttone, srate;
    Knob delaydiv, delayfb, delaytone, delaymix, volume;
    juce::ComboBox waveBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttachment;

    juce::Rectangle<int> synthPanel, drivePanel, delayPanel;

    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessorEditor)
};
