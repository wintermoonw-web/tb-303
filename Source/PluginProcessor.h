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

    const juce::String getName() const override { return "Acidline To Be 303"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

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

    double sr = 44100.0;
    double phase = 0.0;
    double currentFreq = 110.0;
    double targetFreq = 110.0;
    bool gateOn = false;
    bool accentOn = false;
    float ampEnv = 0.0f, filtEnv = 0.0f;
    std::vector<int> heldNotes;

    // Как в TB-303: затухающая огибающая громкости, конденсатор акцента и память об акценте ноты
    float vegEnv = 0.0f, accentCap = 0.0f;
    bool envAccented = false;

    float stage[4] { 0, 0, 0, 0 };
    float fbLow = 0.0f;   // состояние ФВЧ в обратной связи фильтра
    float smoothFc = 800.0f, smoothRz = 0.0f;   // сглаженные частота и резонанс фильтра

    // Драйв: HiPass перед дисторшном, фильтр тона, понижение частоты дискретизации
    float hpLp1 = 0.0f, hpLp2 = 0.0f;
    float distToneState = 0.0f;
    float holdValue = 0.0f;
    double holdPhase = 1.0;
    float smoothOverdrive = 0.0f, smoothDistortion = 0.0f;

    // Дилей
    static constexpr int maxDelaySeconds = 8;
    std::vector<float> delayBufL, delayBufR;
    int delayWritePos = 0;
    float delayLpL = 0.0f, delayLpR = 0.0f;
    float smoothDelaySamples = 0.0f;

    double getBpm();
    float processFilter (float in, float cutoffHz, float resonance);
    float processDrive (float in, float overdrive, float distortion,
                        float hiPassHz, float toneHz, float crushRate);
    void noteOn (int note, int velocity);
    void noteOff (int note);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TB303AudioProcessor)
};
