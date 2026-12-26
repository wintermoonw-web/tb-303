#include "PluginProcessor.h"
#include "PluginEditor.h"

static float midiToHz (int note) { return 440.0f * std::pow (2.0f, (note - 69) / 12.0f); }

juce::AudioProcessorValueTreeState::ParameterLayout TB303AudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<juce::AudioParameterChoice> ("wave", "Waveform",
           juce::StringArray { "Saw", "Square" }, 0));
    l.add (std::make_unique<P> ("cutoff", "Cutoff",
           juce::NormalisableRange<float> (200.0f, 5000.0f, 0.0f, 0.35f), 800.0f));   // как у 303: почти экспоненциальная ручка, макс. около 5 кГц
    l.add (std::make_unique<P> ("reso", "Resonance",
           juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f, 1.8f), 0.5f));   // почти ничего в начале хода, свист только ближе к максимуму
    l.add (std::make_unique<P> ("envmod", "Env Mod",
           juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f, 0.8f), 0.5f));
    l.add (std::make_unique<P> ("decay", "Decay",
           juce::NormalisableRange<float> (0.2f, 2.0f, 0.0f, 0.5f), 0.3f));   // у 303 decay от 200 мс до 2 с
    l.add (std::make_unique<P> ("accent", "Accent",
           juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f));
    l.add (std::make_unique<P> ("slide", "Slide Time",
           juce::NormalisableRange<float> (0.01f, 0.3f), 0.06f));
    l.add (std::make_unique<P> ("overdrive", "Overdrive",
           juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    l.add (std::make_unique<P> ("distortion", "Distortion",
           juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    l.add (std::make_unique<P> ("disttone", "Dist Tone",
           juce::NormalisableRange<float> (500.0f, 16000.0f, 0.0f, 0.4f), 8000.0f));
    l.add (std::make_unique<P> ("delaytime", "Delay Time",
           juce::NormalisableRange<float> (0.02f, 2.0f, 0.0f, 0.5f), 0.375f));
    l.add (std::make_unique<P> ("delayfb", "Delay Feedback",
           juce::NormalisableRange<float> (0.0f, 0.95f), 0.4f));
    l.add (std::make_unique<P> ("delaytone", "Delay Tone",
           juce::NormalisableRange<float> (500.0f, 12000.0f, 0.0f, 0.4f), 4000.0f));
    l.add (std::make_unique<P> ("delaymix", "Delay Mix",
           juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    l.add (std::make_unique<P> ("volume", "Volume",
           juce::NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    return l;
}

TB303AudioProcessor::TB303AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

void TB303AudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    phase = 0.0;
    for (auto& s : stage) s = 0.0f;
    ampEnv = filtEnv = accentEnv = 0.0f;
    distToneState = 0.0f;
    smoothOverdrive = apvts.getRawParameterValue ("overdrive")->load();
    smoothDistortion = apvts.getRawParameterValue ("distortion")->load();
    heldNotes.clear();
    gateOn = false;

    // Дилей: буфер на максимальное время плюс запас
    const int delaySize = (int) (sr * maxDelaySeconds) + 8;
    delayBufL.assign ((size_t) delaySize, 0.0f);
    delayBufR.assign ((size_t) delaySize, 0.0f);
    delayWritePos = 0;
    delayLpL = delayLpR = 0.0f;
    smoothDelaySamples = apvts.getRawParameterValue ("delaytime")->load() * (float) sr;
}

bool TB303AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TB303AudioProcessor::noteOn (int note, int velocity)
{
    const bool legato = gateOn;           // нота взята поверх другой: скольжение без перезапуска огибающей
    heldNotes.push_back (note);
    currentNote = note;
    targetFreq = midiToHz (note);
    accentOn = velocity >= 100;

    if (! legato)
    {
        currentFreq = targetFreq;
        filtEnv = 1.0f;
        ampEnv = 1.0f;
    }
    else if (accentOn)
    {
        filtEnv = 1.0f;
    }
    gateOn = true;
}

void TB303AudioProcessor::noteOff (int note)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    if (heldNotes.empty())
    {
        gateOn = false;
        currentNote = -1;
    }
    else
    {
        currentNote = heldNotes.back();
        targetFreq = midiToHz (currentNote);
    }
}

float TB303AudioProcessor::processFilter (float in, float cutoffHz, float resonance)
{
    cutoffHz = juce::jlimit (20.0f, (float) (sr * 0.45), cutoffHz);
    const float g = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * cutoffHz / (float) sr);
    const float k = resonance * 4.0f;

    float x = in - k * stage[3];
    x = std::tanh (x);
    stage[0] += g * (x - stage[0]);
    stage[1] += g * (stage[0] - stage[1]);
    stage[2] += g * (stage[1] - stage[2]);
    stage[3] += g * (stage[2] - stage[3]);
    return stage[3];
}

// Овердрайв: мягкое асимметричное насыщение (ламповый стиль, добавляет чётные гармоники).
// Дисторшн: жёсткий клиппинг с большим усилением, затем фильтр тона срезает колючие верха.
float TB303AudioProcessor::processDrive (float in, float overdrive, float distortion, float toneHz)
{
    float y = in;

    if (overdrive > 0.001f)
    {
        const float gain = 1.0f + overdrive * 8.0f;
        const float bias = 0.15f * overdrive;
        const float biasOut = std::tanh (bias * gain);
        y = std::tanh (y * gain + bias * gain) - biasOut;
        y /= (1.0f + overdrive * 0.8f);          // компенсация громкости
    }

    if (distortion > 0.001f)
    {
        const float gain = 1.0f + distortion * 40.0f;
        float x = y * gain;
        x = juce::jlimit (-1.0f, 1.0f, x * 0.9f);  // жёсткий клиппинг
        x = x - (x * x * x) * 0.15f;               // лёгкое сглаживание углов
        y = x / (1.0f + distortion * 1.5f);        // компенсация громкости

        // Фильтр тона: однополюсный ФНЧ после искажения
        toneHz = juce::jlimit (200.0f, (float) (sr * 0.45), toneHz);
        const float a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * toneHz / (float) sr);
        distToneState += a * (y - distToneState);
        y = distToneState;
    }
    else
    {
        distToneState = y;
    }

    return y;
}

void TB303AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    const bool square = apvts.getRawParameterValue ("wave")->load() > 0.5f;
    const float cutoff = apvts.getRawParameterValue ("cutoff")->load();
    const float reso = apvts.getRawParameterValue ("reso")->load();
    const float envmod = apvts.getRawParameterValue ("envmod")->load();
    const float decay = apvts.getRawParameterValue ("decay")->load();
    const float accentAmt = apvts.getRawParameterValue ("accent")->load();
    const float slideTime = apvts.getRawParameterValue ("slide")->load();
    const float overdriveTarget = apvts.getRawParameterValue ("overdrive")->load();
    const float distortionTarget = apvts.getRawParameterValue ("distortion")->load();
    const float distTone = apvts.getRawParameterValue ("disttone")->load();
    const float delayTimeSec = apvts.getRawParameterValue ("delaytime")->load();
    const float delayFb = apvts.getRawParameterValue ("delayfb")->load();
    const float delayTone = apvts.getRawParameterValue ("delaytone")->load();
    const float delayMix = apvts.getRawParameterValue ("delaymix")->load();
    const float volume = apvts.getRawParameterValue ("volume")->load();

    const float filtDecayCoef = std::exp (-1.0f / (decay * (float) sr));
    const float ampReleaseCoef = std::exp (-1.0f / (0.01f * (float) sr));
    const float slideCoef = std::exp (-1.0f / (slideTime * (float) sr));
    const float accentDecayCoef = std::exp (-1.0f / (0.2f * (float) sr));
    const float smoothCoef = std::exp (-1.0f / (0.005f * (float) sr));   // сглаживание ручек драйва, 5 мс

    // Дилей: плавное изменение времени (без щелчков), фильтр тона в цепи обратной связи
    const float delayTargetSamples = juce::jlimit (1.0f, (float) (sr * maxDelaySeconds) - 2.0f,
                                                   delayTimeSec * (float) sr);
    const float delaySmoothCoef = std::exp (-1.0f / (0.05f * (float) sr));  // 50 мс
    const float delayLpA = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi
                                            * juce::jlimit (200.0f, (float) (sr * 0.45), delayTone) / (float) sr);
    const int delaySize = (int) delayBufL.size();

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    auto it = midi.begin();

    for (int i = 0; i < numSamples; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            auto msg = (*it).getMessage();
            if (msg.isNoteOn())       noteOn (msg.getNoteNumber(), msg.getVelocity());
            else if (msg.isNoteOff()) noteOff (msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { heldNotes.clear(); gateOn = false; }
            ++it;
        }

        // Скольжение высоты (портаменто)
        currentFreq = targetFreq + (currentFreq - targetFreq) * slideCoef;

        // Огибающие
        filtEnv *= filtDecayCoef;
        if (accentOn) accentEnv = 1.0f; else accentEnv *= accentDecayCoef;
        const float ampTarget = gateOn ? 1.0f : 0.0f;
        ampEnv += (ampTarget - ampEnv) * (1.0f - ampReleaseCoef);

        // Осциллятор (наивный, с простой полиблеп-коррекцией для пилы)
        const double inc = currentFreq / sr;
        phase += inc;
        if (phase >= 1.0) phase -= 1.0;

        float osc;
        if (square)
        {
            osc = phase < 0.5 ? 1.0f : -1.0f;
        }
        else
        {
            osc = (float) (2.0 * phase - 1.0);
            const double t = phase;
            if (t < inc)
            {
                const double d = t / inc;
                osc -= (float) (d + d - d * d - 1.0);
            }
            else if (t > 1.0 - inc)
            {
                const double d = (t - 1.0) / inc;
                osc -= (float) (d * d + d + d + 1.0);
            }
        }

        // Фильтр с огибающей и акцентом
        const float accentBoost = accentOn ? accentAmt : accentEnv * accentAmt;
        const float envAmount = filtEnv * (envmod * 3500.0f + accentBoost * 2500.0f);
        const float fc = cutoff + envAmount;
        const float rz = juce::jlimit (0.0f, 1.0f, reso + accentBoost * 0.2f);
        float y = processFilter (osc * 0.6f, fc, rz);

        // Овердрайв и дисторшн (после фильтра, до усилителя)
        smoothOverdrive = overdriveTarget + (smoothOverdrive - overdriveTarget) * smoothCoef;
        smoothDistortion = distortionTarget + (smoothDistortion - distortionTarget) * smoothCoef;
        y = processDrive (y * 2.0f, smoothOverdrive, smoothDistortion, distTone);

        // Усилитель
        const float level = ampEnv * volume * (1.0f + (accentOn ? accentAmt * 0.5f : 0.0f));
        y = std::tanh (y) * level;

        // Дилей (после усилителя, чтобы хвост звучал после отпускания ноты)
        smoothDelaySamples = delayTargetSamples + (smoothDelaySamples - delayTargetSamples) * delaySmoothCoef;

        float readPos = (float) delayWritePos - smoothDelaySamples;
        while (readPos < 0.0f) readPos += (float) delaySize;
        const int r0 = (int) readPos;
        const int r1 = (r0 + 1) % delaySize;
        const float frac = readPos - (float) r0;

        const float dryL = y;
        const float dryR = y;

        // Левый канал: прямое эхо. Правый: то же эхо, но с небольшим сдвигом для ширины
        const float echoL = delayBufL[(size_t) r0] + frac * (delayBufL[(size_t) r1] - delayBufL[(size_t) r0]);
        const float echoR = delayBufR[(size_t) r0] + frac * (delayBufR[(size_t) r1] - delayBufR[(size_t) r0]);

        delayLpL += delayLpA * (echoL - delayLpL);
        delayLpR += delayLpA * (echoR - delayLpR);

        // Пинг-понг: обратная связь перекрёстная, левый вход идёт в правый буфер и наоборот
        delayBufL[(size_t) delayWritePos] = dryL + delayLpR * delayFb;
        delayBufR[(size_t) delayWritePos] = dryR + delayLpL * delayFb;
        delayWritePos = (delayWritePos + 1) % delaySize;

        const float outL = dryL + echoL * delayMix;
        const float outR = dryR + echoR * delayMix;

        left[i] = outL;
        if (right) right[i] = outR;

        // Акцент срабатывает на одну ноту: снимаем флаг, когда нота отпущена
        if (! gateOn) accentOn = false;
    }

    midi.clear();
}

juce::AudioProcessorEditor* TB303AudioProcessor::createEditor()
{
    return new TB303AudioProcessorEditor (*this);
}

void TB303AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TB303AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TB303AudioProcessor();
}
