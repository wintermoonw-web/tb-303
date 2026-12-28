#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class AcidLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

// Механический ползунок формы волны: слева пила, справа квадрат
class WaveSwitch : public juce::Button
{
public:
    WaveSwitch() : juce::Button ("Waveform") {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// Вся панель рисуется в размере эскиза 1100 x 680, редактор только масштабирует её
class AcidPanel : public juce::Component
{
public:
    explicit AcidPanel (TB303AudioProcessor&);
    ~AcidPanel() override;
    void paint (juce::Graphics&) override;

private:
    struct Knob
    {
        juce::String name;
        float x, y, d;   // центр и диаметр на плоской панели
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    AcidLookAndFeel lookAndFeel;
    juce::OwnedArray<Knob> knobs;
    WaveSwitch waveButton;
    std::unique_ptr<juce::ParameterAttachment> waveAttachment;
    juce::Typeface::Ptr titleFace;
    juce::Image wood;

    void addKnob (TB303AudioProcessor&, const char* id, const char* name, float x, float y, float d);
    void drawWood();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidPanel)
};

class TB303AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit TB303AudioProcessorEditor (TB303AudioProcessor&);
    void resized() override;

private:
    AcidPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessorEditor)
};
