#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    float midiToHz (int note) { return 440.0f * std::pow (2.0f, (float) (note - 69) / 12.0f); }

    // Длительности дилея в долях (четверть = 1), по возрастанию
    const juce::StringArray delayNames { "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8",
                                         "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2" };
    const double delayBeats[] = { 0.125, 1.0 / 6.0, 0.1875, 0.25, 1.0 / 3.0, 0.375, 0.5,
                                  2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0 };

    using FloatParam = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;
    using KnobRange = juce::NormalisableRange<float>;

    // Значение показывается как положение ручки в процентах
    std::unique_ptr<FloatParam> percentParam (const char* id, const char* name, KnobRange range, float def)
    {
        auto attr = Attr()
            .withStringFromValueFunction ([range] (float v, int)
                { return juce::String (juce::roundToInt (range.convertTo0to1 (v) * 100.0f)) + " %"; })
            .withValueFromStringFunction ([range] (const juce::String& s)
                { return range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, s.getFloatValue() / 100.0f)); });
        return std::make_unique<FloatParam> (juce::ParameterID { id, 1 }, name, range, def, attr);
    }

    std::unique_ptr<FloatParam> hzParam (const char* id, const char* name, KnobRange range, float def)
    {
        auto attr = Attr()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
        return std::make_unique<FloatParam> (juce::ParameterID { id, 1 }, name, range, def, attr);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TB303AudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "wave", 1 }, "Waveform",
           juce::StringArray { "Saw", "Square" }, 0));
    l.add (hzParam      ("cutoff",     "Cutoff",     KnobRange (200.0f, 5000.0f, 0.0f, 0.35f), 800.0f));
    l.add (percentParam ("reso",       "Resonance",  KnobRange (0.0f, 1.0f, 0.0f, 1.8f), 0.5f));
    l.add (percentParam ("envmod",     "Env Mod",    KnobRange (0.0f, 1.0f, 0.0f, 0.8f), 0.5f));
    l.add (percentParam ("decay",      "Decay",      KnobRange (0.2f, 2.0f, 0.0f, 0.5f), 0.3f));
    l.add (percentParam ("accent",     "Accent",     KnobRange (0.0f, 1.0f), 0.6f));
    l.add (percentParam ("slide",      "Slide Time", KnobRange (0.01f, 0.3f), 0.06f));
    l.add (percentParam ("overdrive",  "Overdrive",  KnobRange (0.0f, 1.0f), 0.0f));
    l.add (hzParam      ("hipass",     "Dist HiPass", KnobRange (20.0f, 2000.0f, 0.0f, 0.4f), 20.0f));
    l.add (percentParam ("distortion", "Distortion", KnobRange (0.0f, 1.0f), 0.0f));
    l.add (percentParam ("disttone",   "Dist Tone",  KnobRange (500.0f, 16000.0f, 0.0f, 0.4f), 8000.0f));
    l.add (hzParam      ("srate",      "Sample Rate", KnobRange (1000.0f, 48000.0f, 0.0f, 0.35f), 48000.0f));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "delaydiv", 1 }, "Delay Time",
           delayNames, 8));
    l.add (percentParam ("delayfb",    "Delay Feedback", KnobRange (0.0f, 0.95f), 0.4f));
    l.add (percentParam ("delaytone",  "Delay Tone", KnobRange (500.0f, 12000.0f, 0.0f, 0.4f), 4000.0f));
    l.add (percentParam ("delaymix",   "Delay Mix",  KnobRange (0.0f, 1.0f), 0.0f));

    l.add (percentParam ("drivemix",   "Drive Mix",  KnobRange (0.0f, 1.0f), 1.0f));

    auto volAttr = Attr()
        .withStringFromValueFunction ([] (float v, int)
            { return v <= 0.0001f ? juce::String ("-inf dB")
                                  : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB"; })
        .withValueFromStringFunction ([] (const juce::String& s)
            { return s.startsWithIgnoreCase ("-inf") ? 0.0f
                        : juce::Decibels::decibelsToGain (s.getFloatValue()); });
    l.add (std::make_unique<FloatParam> (juce::ParameterID { "volume", 1 }, "Volume",
           KnobRange (0.0f, 1.0f), 0.7f, volAttr));
    return l;
}

TB303AudioProcessor::TB303AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

double TB303AudioProcessor::getBpm()
{
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 0.0)
                    return *bpm;
    return 120.0;   // если хост не сообщает темп
}

void TB303AudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    phase = 0.0;
    for (auto& s : stage) s = 0.0f;
    fbLow = 0.0f;
    ampEnv = filtEnv = vegEnv = accentCap = 0.0f;
    envAccented = false;
    hpLp1 = hpLp2 = distToneState = holdValue = 0.0f;
    holdPhase = 1.0;
    smoothOverdrive = apvts.getRawParameterValue ("overdrive")->load();
    smoothDistortion = apvts.getRawParameterValue ("distortion")->load();
    smoothFc = apvts.getRawParameterValue ("cutoff")->load();
    smoothRz = apvts.getRawParameterValue ("reso")->load();
    heldNotes.clear();
    gateOn = accentOn = false;

    const auto size = (size_t) (sr * maxDelaySeconds) + 8;
    delayBufL.assign (size, 0.0f);
    delayBufR.assign (size, 0.0f);
    delayWritePos = 0;
    delayLpL = delayLpR = 0.0f;
    smoothDelaySamples = 0.0f;
}

bool TB303AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void TB303AudioProcessor::noteOn (int note, int velocity)
{
    const bool legato = gateOn;
    heldNotes.push_back (note);
    targetFreq = midiToHz (note);
    accentOn = velocity >= 100;

    if (! legato)
    {
        currentFreq = targetFreq;
        filtEnv = 1.0f;
        vegEnv = 1.0f;
        envAccented = accentOn;   // слайд-нота огибающую не перезапускает
    }
    gateOn = true;
}

void TB303AudioProcessor::noteOff (int note)
{
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    if (heldNotes.empty())
        gateOn = false;
    else
        targetFreq = midiToHz (heldNotes.back());
}

// Диодная лесенка в духе TB-303: каскады влияют друг на друга, первый конденсатор вдвое меньше,
// в обратной связи стоит ФВЧ (около 150 Hz). Считается с 8-кратной передискретизацией.
float TB303AudioProcessor::processFilter (float in, float cutoffHz, float resonance)
{
    constexpr int oversample = 8;
    const float fsOs = (float) sr * oversample;
    cutoffHz = juce::jlimit (20.0f, 12000.0f, cutoffHz);

    // 0.67 ставит резонансный пик примерно на частоту, которую показывает ручка Cutoff
    const float w = juce::MathConstants<float>::twoPi * cutoffHz * 0.67f / fsOs;
    const float hpA = juce::MathConstants<float>::twoPi * 150.0f / fsOs;
    const float k = resonance * 22.0f;     // максимум чуть ниже самовозбуждения, как у оригинала

    auto slope = [w, k, in, this] (const float* s, float* d)
    {
        const float u  = in - k * (s[3] - fbLow);
        const float d0 = std::tanh (u - s[0]);
        const float d1 = std::tanh (s[0] - s[1]);
        const float d2 = std::tanh (s[1] - s[2]);
        const float d3 = std::tanh (s[2] - s[3]);
        d[0] = 2.0f * w * (d0 - d1);
        d[1] = w * (d1 - d2);
        d[2] = w * (d2 - d3);
        d[3] = w * d3;
    };

    for (int n = 0; n < oversample; ++n)
    {
        float a[4], b[4], mid[4];
        slope (stage, a);
        for (int i = 0; i < 4; ++i) mid[i] = stage[i] + a[i];
        slope (mid, b);
        for (int i = 0; i < 4; ++i) stage[i] += 0.5f * (a[i] + b[i]);
        fbLow += hpA * (stage[3] - fbLow);
    }

    // Возвращаем громкость, которую съедает большой резонанс
    return stage[3] * (1.0f + k * 0.2f);
}

// Цепь: овердрайв -> HiPass -> дисторшн -> тон -> Sample Rate
float TB303AudioProcessor::processDrive (float in, float overdrive, float distortion,
                                         float hiPassHz, float toneHz, float crushRate)
{
    float y = in;
    const float twoPiOverSr = juce::MathConstants<float>::twoPi / (float) sr;

    if (overdrive > 0.001f)
    {
        const float gain = 1.0f + overdrive * 8.0f;
        const float bias = 0.15f * overdrive;
        y = std::tanh (y * gain + bias * gain) - std::tanh (bias * gain);
        y /= (1.0f + overdrive * 0.8f);
    }

    // HiPass 12 дБ/окт (два однополюсных звена), на 20 Hz выключен
    const float hpA = 1.0f - std::exp (-twoPiOverSr * hiPassHz);
    hpLp1 += hpA * (y - hpLp1);
    const float hp1 = y - hpLp1;
    hpLp2 += hpA * (hp1 - hpLp2);
    if (hiPassHz > 21.0f)
        y = hp1 - hpLp2;

    if (distortion > 0.001f)
    {
        float x = juce::jlimit (-1.0f, 1.0f, y * (1.0f + distortion * 40.0f) * 0.9f);
        x -= (x * x * x) * 0.15f;
        y = x / (1.0f + distortion * 1.5f);

        const float a = 1.0f - std::exp (-twoPiOverSr * juce::jmin (toneHz, (float) (sr * 0.45)));
        distToneState += a * (y - distToneState);
        y = distToneState;
    }
    else
    {
        distToneState = y;
    }

    // Sample Rate: удерживаем отсчёт, пока не наступит следующий такт пониженной частоты
    if (crushRate < 47900.0f && crushRate < (float) sr)
    {
        holdPhase += crushRate / sr;
        if (holdPhase >= 1.0)
        {
            holdPhase -= std::floor (holdPhase);
            holdValue = y;
        }
        y = holdValue;
    }

    return y;
}

void TB303AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    auto value = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const bool square = value ("wave") > 0.5f;
    const float cutoff = value ("cutoff"), reso = value ("reso"), envmod = value ("envmod");
    const float decay = value ("decay"), accentAmt = value ("accent"), slideTime = value ("slide");
    const float overdrive = value ("overdrive"), distortion = value ("distortion");
    const float hiPass = value ("hipass"), distTone = value ("disttone"), crushRate = value ("srate");
    const float delayFb = value ("delayfb"), delayTone = value ("delaytone"), delayMix = value ("delaymix");
    const float driveMix = value ("drivemix");
    const float volume = value ("volume");
    const int division = juce::jlimit (0, delayNames.size() - 1, juce::roundToInt (value ("delaydiv")));

    const float fs = (float) sr;
    const float filtDecayCoef = std::exp (-1.0f / (decay * fs));
    const float ampCoef = 1.0f - std::exp (-1.0f / (0.01f * fs));
    const float ampAttackCoef = 1.0f - std::exp (-1.0f / (0.0015f * fs));
    const float paramSmoothCoef = 1.0f - std::exp (-1.0f / (0.002f * fs));
    const float slideCoef = std::exp (-1.0f / (slideTime * fs));
    const float accentedDecayCoef = std::exp (-1.0f / (0.2f * fs));   // на акценте Decay всегда минимальный
    const float vegCoef = std::exp (-1.0f / (1.2f * fs));
    const float capUp = 1.0f - std::exp (-1.0f / (0.03f * fs));
    const float capDown = 1.0f - std::exp (-1.0f / (0.15f * fs));
    // Env Mod: размах в октавах; даже на нуле огибающая немного открывает фильтр
    const float envOctaves = 0.6f + 3.4f * envmod;
    const float smoothCoef = std::exp (-1.0f / (0.005f * fs));

    const int delaySize = (int) delayBufL.size();
    const float delayTarget = juce::jlimit (1.0f, (float) (delaySize - 4),
                                            (float) (delayBeats[division] * 60.0 / getBpm() * sr));
    if (smoothDelaySamples < 1.0f) smoothDelaySamples = delayTarget;
    const float delaySmoothCoef = std::exp (-1.0f / (0.05f * fs));
    const float delayLpA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                            * juce::jmin (delayTone, fs * 0.45f) / fs);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    auto it = midi.begin();

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            const auto msg = (*it).getMessage();
            if (msg.isNoteOn())       noteOn (msg.getNoteNumber(), msg.getVelocity());
            else if (msg.isNoteOff()) noteOff (msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) { heldNotes.clear(); gateOn = false; }
            ++it;
        }

        currentFreq = targetFreq + (currentFreq - targetFreq) * (double) slideCoef;

        filtEnv *= envAccented ? accentedDecayCoef : filtDecayCoef;
        vegEnv *= vegCoef;
        ampEnv += ((gateOn ? vegEnv : 0.0f) - ampEnv) * (gateOn ? ampAttackCoef : ampCoef);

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
            if (phase < inc)
            {
                const double d = phase / inc;
                osc -= (float) (d + d - d * d - 1.0);
            }
            else if (phase > 1.0 - inc)
            {
                const double d = (phase - 1.0) / inc;
                osc -= (float) (d * d + d + d + 1.0);
            }
        }

        const float accentBoost = accentOn ? accentAmt : 0.0f;

        // Конденсатор акцента не успевает разрядиться между частыми акцентами, и подъём накапливается
        const float capTarget = envAccented ? filtEnv * accentAmt : 0.0f;
        accentCap += (capTarget - accentCap) * (capTarget > accentCap ? capUp : capDown);

        // Частота меняется по экспоненте. Вычитание 0.3 повторяет оригинал: чем больше Env Mod,
        // тем ниже фильтр опускается после затухания и тем выше взлетает в начале ноты
        const float octaves = envOctaves * (filtEnv - 0.3f) + accentCap * (1.2f + 1.3f * reso);
        const float fcTarget = cutoff * std::pow (2.0f, octaves);
        const float rzTarget = juce::jlimit (0.0f, 1.0f, reso + accentBoost * 0.2f);
        // Сглаживание: резкий скачок частоты или резонанса при ударе ноты заставляет фильтр звенеть щелчком
        smoothFc += (fcTarget - smoothFc) * paramSmoothCoef;
        smoothRz += (rzTarget - smoothRz) * paramSmoothCoef;
        float y = processFilter (osc * 0.6f, smoothFc, smoothRz);

        smoothOverdrive = overdrive + (smoothOverdrive - overdrive) * smoothCoef;
        smoothDistortion = distortion + (smoothDistortion - distortion) * smoothCoef;
        const float dry = y * 2.0f;
        const float wet = processDrive (dry, smoothOverdrive, smoothDistortion, hiPass, distTone, crushRate);
        y = dry + driveMix * (wet - dry);

        y = std::tanh (y) * ampEnv * volume * (1.0f + (accentOn ? accentAmt * 0.5f : 0.0f));

        // Стерео пинг-понг дилей
        smoothDelaySamples = delayTarget + (smoothDelaySamples - delayTarget) * delaySmoothCoef;
        float readPos = (float) delayWritePos - smoothDelaySamples;
        if (readPos < 0.0f) readPos += (float) delaySize;
        const int r0 = (int) readPos % delaySize;
        const int r1 = (r0 + 1) % delaySize;
        const float frac = readPos - std::floor (readPos);

        const float echoL = delayBufL[(size_t) r0] + frac * (delayBufL[(size_t) r1] - delayBufL[(size_t) r0]);
        const float echoR = delayBufR[(size_t) r0] + frac * (delayBufR[(size_t) r1] - delayBufR[(size_t) r0]);
        delayLpL += delayLpA * (echoL - delayLpL);
        delayLpR += delayLpA * (echoR - delayLpR);

        // Вход только в левый канал, обратная связь перекрёстная
        delayBufL[(size_t) delayWritePos] = y + delayLpR * delayFb;
        delayBufR[(size_t) delayWritePos] = delayLpL * delayFb;
        delayWritePos = (delayWritePos + 1) % delaySize;

        left[i] = y + echoL * delayMix;
        if (right != nullptr) right[i] = y + echoR * delayMix;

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
