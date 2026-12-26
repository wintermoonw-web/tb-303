#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Внешний вид ручек в стиле TB-303: чёрный колпачок с рифлёной кромкой и белой меткой
class TB303LookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

class TB303AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit TB303AudioProcessorEditor (TB303AudioProcessor&);
    ~TB303AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    TB303AudioProcessor& processor;
    TB303LookAndFeel lookAndFeel;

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

    // Границы секций панели, чтобы рисовать подписи и линии в paint()
    juce::Rectangle<int> synthPanel, drivePanel, delayPanel;

    void setupKnob (Knob& k, const juce::String& paramId, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessorEditor)
};
