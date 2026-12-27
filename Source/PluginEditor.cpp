#include "PluginEditor.h"

namespace
{
    const juce::Colour panelSilver  (0xffdcdee1);   // светло-серебристая панель, верх
    const juce::Colour panelDark    (0xffb4b8bd);   // низ панели
    const juce::Colour stripeOrange (0xff3ddc97);   // акцентная полоса
    const juce::Colour inkDark      (0xff1d1d1f);   // цвет надписей и делений
    const juce::Colour knobBlack    (0xff17171a);
}

//==============================================================================
// Ручки

void TB303LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                         juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (10.0f);   // ручка около 42 пикселей
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Шкала с делениями вокруг ручки: 11 штрихов, как на оригинале
    g.setColour (inkDark);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = rotaryStartAngle + (float) i / 10.0f * (rotaryEndAngle - rotaryStartAngle);
        const float inner = radius + 2.0f;
        const float outer = radius + (i % 5 == 0 ? 8.0f : 5.0f);
        const float sx = std::sin (a), cy = -std::cos (a);
        g.drawLine (centre.x + sx * inner, centre.y + cy * inner,
                    centre.x + sx * outer, centre.y + cy * outer, i % 5 == 0 ? 1.8f : 1.0f);
    }

    // Тень под ручкой
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (centre.x - radius + 1.5f, centre.y - radius + 3.0f, diameter, diameter);

    // Корпус: чёрный колпачок с лёгким градиентом
    juce::ColourGradient body (juce::Colour (0xfff4f6f8), centre.x - radius * 0.5f, centre.y - radius * 0.6f,
                               juce::Colour (0xff6d737c), centre.x + radius * 0.6f, centre.y + radius * 0.8f, false);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - radius, centre.y - radius, diameter, diameter);

    // Рифлёная кромка
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (centre.x - radius + 1.0f, centre.y - radius + 1.0f, diameter - 2.0f, diameter - 2.0f, 1.2f);

    // Верхняя площадка
    const float topR = radius * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9aa0a8), centre.x - topR, centre.y - topR,
                                             juce::Colour (0xffe6e9ed), centre.x + topR, centre.y + topR, false));
    g.fillEllipse (centre.x - topR, centre.y - topR, topR * 2.0f, topR * 2.0f);

    // Белая метка-указатель
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.8f, -radius + 3.0f, 3.6f, radius * 0.55f, 1.5f);
    g.setColour (knobBlack);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

//==============================================================================
// Переключатель формы волны: плоская серая кнопка с подписью

void TB303LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                     int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f);
    g.setColour (knobBlack);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 14.0f, cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (juce::Colours::white);
    g.fillPath (arrow);
}

juce::Font TB303LookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (14.0f, juce::Font::bold));
}

//==============================================================================

TB303AudioProcessorEditor::TB303AudioProcessorEditor (TB303AudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);

    setupKnob (cutoff, "cutoff", "CUT OFF FREQ");
    setupKnob (reso, "reso", "RESONANCE");
    setupKnob (envmod, "envmod", "ENV MOD");
    setupKnob (decay, "decay", "DECAY");
    setupKnob (accent, "accent", "ACCENT");
    setupKnob (slide, "slide", "SLIDE");
    setupKnob (overdrive, "overdrive", "OVERDRIVE");
    setupKnob (distortion, "distortion", "DISTORTION");
    setupKnob (disttone, "disttone", "DIST TONE");
    setupKnob (delaytime, "delaytime", "TIME");
    setupKnob (delayfb, "delayfb", "FEEDBACK");
    setupKnob (delaytone, "delaytone", "TONE");
    setupKnob (delaymix, "delaymix", "MIX");
    setupKnob (volume, "volume", "VOLUME");

    waveBox.addItem ("SAW", 1);
    waveBox.addItem ("SQUARE", 2);
    waveBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    addAndMakeVisible (waveBox);
    waveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.apvts, "wave", waveBox);

    setSize (560, 348);
}

TB303AudioProcessorEditor::~TB303AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void TB303AudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& text)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    k.slider.setPopupDisplayEnabled (true, true, this);   // значение показывается при вращении
    k.slider.setMouseDragSensitivity (220);               // чуть плавнее, чтобы подкручивать тонко
    addAndMakeVisible (k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    k.label.setColour (juce::Label::textColourId, inkDark);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.apvts, paramId, k.slider);
}

void TB303AudioProcessorEditor::paint (juce::Graphics& g)
{
    // Серебристая панель с вертикальным градиентом
    g.setGradientFill (juce::ColourGradient (panelSilver, 0.0f, 0.0f, panelDark, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // Заголовок в стиле оригинала
    g.setColour (inkDark);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("ACID BASS", 20, 10, 180, 30, juce::Justification::left);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("MONO BASS SYNTH", 190, 17, 300, 20, juce::Justification::left);

    // Оранжевая полоса под заголовком
    g.setColour (stripeOrange);
    g.fillRect (0, 46, getWidth(), 5);

    // Подписи секций и разделительные линии
    auto drawSection = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (inkDark.withAlpha (0.55f));
        g.drawRoundedRectangle (r.toFloat().reduced (2.0f), 6.0f, 1.0f);
        g.setColour (inkDark);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, r.getX() + 10, r.getY() + 4, 200, 14, juce::Justification::left);
    };

    drawSection (synthPanel, "SYNTH");
    drawSection (drivePanel, "DRIVE");
    drawSection (delayPanel, "DELAY / OUT");
}

void TB303AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (46);

    waveBox.setBounds (getWidth() - 120, 14, 100, 26);

    // Три ряда: синтезатор, драйв, дилей с громкостью
    const int rowH = area.getHeight() / 3;
    synthPanel = area.removeFromTop (rowH);
    drivePanel = area.removeFromTop (rowH);
    delayPanel = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<Knob*> knobs)
    {
        row.removeFromTop (16);                // место под подпись секции
        const int w = row.getWidth() / (int) knobs.size();
        for (auto* k : knobs)
        {
            auto col = row.removeFromLeft (w);
            k->label.setBounds (col.removeFromBottom (18));
            k->slider.setBounds (col);
        }
    };

    layoutRow (synthPanel, { &cutoff, &reso, &envmod, &decay, &accent, &slide });
    layoutRow (drivePanel, { &overdrive, &distortion, &disttone });
    layoutRow (delayPanel, { &delaytime, &delayfb, &delaytone, &delaymix, &volume });
}
