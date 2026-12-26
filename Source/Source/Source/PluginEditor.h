#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class TB303AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit TB303AudioProcessorEditor (TB303AudioProcessor&);
    ~TB303AudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    TB303AudioProcessor& processor;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    Knob cutoff, reso, envmod, decay, accent, slide;
    Knob overdrive, distortion, disttone;
    Knob delaytime, delayfb, delaytone, delaymix;
    Knob volume;
    juce::ComboBox waveBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAttachment;

    void setupKnob (Knob& k, const juce::String& paramId, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessorEditor)
};
