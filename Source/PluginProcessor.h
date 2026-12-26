#pragma once
#include <JuceHeader.h>

class TB303AudioProcessor : public juce::AudioProcessor
{
public:
    TB303AudioProcessor();
    ~TB303AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TB303 Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }   // хвост дилея

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Голос
    double sr = 44100.0;
    double phase = 0.0;
    double currentFreq = 110.0;
    double targetFreq = 110.0;
    bool gateOn = false;
    bool accentOn = false;
    int currentNote = -1;
    float ampEnv = 0.0f;
    float filtEnv = 0.0f;
    float accentEnv = 0.0f;
    std::vector<int> heldNotes;

    // Фильтр: четыре каскада по 1 полюсу с обратной связью (лесенка)
    float stage[4] { 0, 0, 0, 0 };

    // Дисторшн: фильтр тона после искажения и сглаженные значения ручек
    float distToneState = 0.0f;
    float smoothOverdrive = 0.0f;
    float smoothDistortion = 0.0f;

    // Дилей: кольцевой буфер на канал, фильтр в цепи обратной связи, сглаженное время
    static constexpr int maxDelaySeconds = 4;
    std::vector<float> delayBufL, delayBufR;
    int delayWritePos = 0;
    float delayLpL = 0.0f, delayLpR = 0.0f;
    float smoothDelaySamples = 0.0f;

    float processFilter (float in, float cutoffHz, float resonance);
    float processDrive (float in, float overdrive, float distortion, float toneHz);
    void noteOn (int note, int velocity);
    void noteOff (int note);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessor)
};
