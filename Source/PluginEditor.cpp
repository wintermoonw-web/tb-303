#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
    const juce::Colour ink (0xff111214);

    // Наклон корпуса: плоские координаты панели (932 x 499) -> экран
    float depth (float y)
    {
        return 1600.0f / (1600.0f - (y - 249.5f) * 0.342f);
    }

    juce::Point<float> tilt (float x, float y)
    {
        const float s = depth (y);
        return { 559.0f + (x - 466.0f) * s, 329.5f + (y - 249.5f) * 0.94f * s };
    }

    // Переносит плоский контур на наклонный корпус. Буквы сжаты по высоте и сильнее сходятся вдаль,
    // чтобы перспектива читалась и на мелком тексте
    juce::Path layFlat (const juce::Path& source, float lean)
    {
        auto map = [lean] (float x, float y)
        {
            // Положение по ширине берётся на средней линии, а наклон одинаковый для любой буквы
            auto p = tilt (x, 46.0f + (y - 46.0f) * 0.78f);
            p.x = tilt (x, 46.0f).x + (y - 46.0f) * lean;
            return p;
        };

        // Прямые дробим, чтобы изгиб проекции был плавным
        juce::Path result;
        juce::PathFlatteningIterator it (source, {}, 0.1f);
        juce::Point<float> last (-1.0e6f, -1.0e6f);
        while (it.next())
        {
            // Новый контур начинается там, где отрезок не продолжает предыдущий
            if (juce::Point<float> (it.x1, it.y1).getDistanceFrom (last) > 0.001f)
                result.startNewSubPath (map (it.x1, it.y1));
            last = { it.x2, it.y2 };
            result.lineTo (map (it.x2, it.y2));
            if (it.closesSubPath)
                result.closeSubPath();
        }
        result.setUsingNonZeroWinding (source.isUsingNonZeroWinding());
        return result;
    }

    juce::Path quad (float x1, float y1, float x2, float y2)
    {
        juce::Path p;
        p.startNewSubPath (tilt (x1, y1));
        p.lineTo (tilt (x2, y1));
        p.lineTo (tilt (x2, y2));
        p.lineTo (tilt (x1, y2));
        p.closeSubPath();
        return p;
    }

    juce::Rectangle<float> circle (float cx, float cy, float r)
    {
        return { cx - r, cy - r, r * 2.0f, r * 2.0f };
    }
}

void AcidLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float pos, float start, float end, juce::Slider& slider)
{
    const float d = (float) juce::jmin (width, height) / 1.5f;
    const float r = d * 0.5f, u = d / 58.0f;
    const float cx = (float) x + (float) width * 0.5f, cy = (float) y + (float) height * 0.5f;
    const float angle = start + pos * (end - start);

    const float tall = slider.getProperties().getWithDefault ("tall", 1.0f);   // высота ручки

    // Шкала: тонкие риски и толстая метка сверху
    g.setColour (ink);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (float) i / 10.0f * (end - start);
        const float sx = std::sin (a), sy = -std::cos (a);
        const float inner = d * 0.57f, outer = d * (i == 5 ? 0.73f : 0.71f);
        g.drawLine (cx + sx * inner, cy + sy * inner, cx + sx * outer, cy + sy * outer,
                    i == 5 ? 5.0f * u : 1.4f);
    }

    // Гнездо в корпусе
    g.setColour (juce::Colour (0xffe9ebed));
    g.fillEllipse (circle (cx, cy, r + 2.0f));
    g.setColour (juce::Colour (0xff17181b));
    g.fillEllipse (circle (cx, cy, r));

    // Сильная тень от ручки вниз и вправо
    for (int i = 7; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.13f));
        g.fillEllipse (circle (cx + 8.0f * u * tall, cy + 13.0f * u * tall, r * 0.70f + (float) i * 1.2f * u));
    }

    // Рифлёный цилиндр: слои снизу вверх
    const float body = r * 0.78f;
    for (float lift = 0.0f; lift <= 10.0f * tall; lift += 1.0f)
    {
        const float ly = cy - lift * u;
        g.setColour (juce::Colour (0xff62676d).brighter (lift * 0.05f));
        g.fillEllipse (circle (cx, ly, body));
    }
    for (int i = 0; i < 30; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 30.0f;
        const float px = cx + std::sin (a) * body * 0.96f, py = cy - std::cos (a) * body * 0.96f;
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawLine (px, py - 10.0f * u * tall, px, py - 1.0f * u, 1.2f * u);
    }

    // Светлая верхушка
    const float cap = r * 0.72f, top = cy - 12.0f * u * tall;
    juce::ColourGradient metal (juce::Colours::white, cx - cap, top - cap,
                                juce::Colour (0xff8a8f96), cx + cap, top + cap, false);
    metal.addColour (0.45, juce::Colour (0xffc3c7cc));
    g.setGradientFill (metal);
    g.fillEllipse (circle (cx, top, cap));
    g.setColour (juce::Colour (0xff6b7077));
    g.drawEllipse (circle (cx, top, cap), 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-2.0f * u, -cap + 1.0f, 4.0f * u, cap * 0.9f, 2.0f * u);
    g.setColour (juce::Colour (0xff3a3d42));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, top));
}

void WaveSwitch::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto area = getLocalBounds().toFloat();
    const auto plate = area.reduced (2.0f, 3.0f);

    // Металлическая рамка и тёмная прорезь
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f1f3), 0.0f, plate.getY(),
                                             juce::Colour (0xff70757b), 0.0f, plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 5.0f);
    const auto slot = plate.reduced (4.0f, 4.0f);
    g.setColour (juce::Colour (0xff0d0e10));
    g.fillRoundedRectangle (slot, 3.0f);

    // Движок с рифлением и тенью
    const float w = slot.getWidth() * 0.46f;
    const float x = getToggleState() ? slot.getRight() - w : slot.getX();
    const juce::Rectangle<float> thumb (x, area.getY() + 1.0f, w, area.getHeight() - 7.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (thumb.translated (2.0f, 4.0f), 3.0f);
    g.setColour (juce::Colour (0xff5d6268));
    g.fillRoundedRectangle (thumb.translated (0.0f, 3.0f), 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, thumb.getX(), thumb.getY(),
                                             juce::Colour (highlighted ? 0xffb4b9bf : 0xff9a9fa6),
                                             thumb.getRight(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 3.0f);
    for (int i = -2; i <= 2; ++i)
    {
        const float lx = thumb.getCentreX() + (float) i * 5.0f;
        g.setColour (juce::Colour (0xff5d6268));
        g.fillRect (lx - 1.0f, thumb.getY() + 4.0f, 1.5f, thumb.getHeight() - 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRect (lx + 0.5f, thumb.getY() + 4.0f, 1.0f, thumb.getHeight() - 8.0f);
    }
}

void AcidPanel::addKnob (TB303AudioProcessor& p, const char* id, const char* name, float x, float y, float d)
{
    auto* k = knobs.add (new Knob());
    k->name = name;
    k->x = x; k->y = y; k->d = d;

    auto& s = k->slider;
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s.setMouseDragSensitivity (220);
    s.setPopupDisplayEnabled (true, true, this);   // значение при наведении и вращении
    addAndMakeVisible (s);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, s);

    const auto c = tilt (x, y);
    const int size = juce::roundToInt (d * depth (y) * 1.5f);
    s.setBounds (juce::Rectangle<int> (size, size).withCentre (c.roundToInt()));
}

AcidPanel::AcidPanel (TB303AudioProcessor& p)
{
    setLookAndFeel (&lookAndFeel);
    titleFace = juce::Typeface::createSystemTypefaceFor (BinaryData::AudiowideRegular_ttf,
                                                         BinaryData::AudiowideRegular_ttfSize);

    const char* ids[]   = { "cutoff", "reso", "envmod", "decay", "accent", "slide" };
    const char* names[] = { "CUT OFF FREQ", "RESONANCE", "ENV MOD", "DECAY", "ACCENT", "SLIDE" };
    for (int i = 0; i < 6; ++i)
        addKnob (p, ids[i], names[i], 216.0f + 100.0f * (float) i, 176.0f, 58.0f);

    const char* dIds[]   = { "overdrive", "srate", "distortion", "disttone", "hipass", "drivemix" };
    const char* dNames[] = { "OVERDRIVE", "SAMPLE RATE", "DISTORTION", "DIST TONE", "HIPASS", "MIX" };
    for (int i = 0; i < 6; ++i)
        addKnob (p, dIds[i], dNames[i], 91.0f + 93.0f * (float) i, 327.0f, 58.0f);

    const char* tIds[]   = { "delaydiv", "delayfb", "delaytone", "delaymix" };
    const char* tNames[] = { "TIME", "FEEDBACK", "TONE", "MIX" };
    for (int i = 0; i < 4; ++i)
        addKnob (p, tIds[i], tNames[i], 115.0f + 140.0f * (float) i, 451.0f, 58.0f);

    addKnob (p, "volume", "VOLUME", 770.0f, 371.0f, 110.0f);
    knobs.getLast()->slider.getProperties().set ("tall", 0.5f);   // более плоская

    addAndMakeVisible (waveButton);
    // Ровно посередине между надписью Waveform и чёрной чертой
    const juce::Point<float> c (tilt (821.0f, 58.0f).x,
                                (tilt (821.0f, 32.0f).y + 6.0f + tilt (821.0f, 82.0f).y) * 0.5f);
    waveButton.setBounds (juce::Rectangle<int> (86, 26).withCentre (c.roundToInt()));
    waveAttachment = std::make_unique<juce::ParameterAttachment> (
        *p.apvts.getParameter ("wave"),
        [this] (float v) { waveButton.setToggleState (v > 0.5f, juce::dontSendNotification);
                           waveButton.repaint(); });
    waveAttachment->sendInitialUpdate();
    waveButton.onClick = [this]
    { waveAttachment->setValueAsCompleteGesture (waveButton.getToggleState() ? 0.0f : 1.0f); };

    setSize (1100, 680);
    drawWood();
}

AcidPanel::~AcidPanel()
{
    setLookAndFeel (nullptr);
}

void AcidPanel::drawWood()
{
    wood = juce::Image (juce::Image::RGB, 1100, 680, true);
    juce::Graphics g (wood);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2a12), 0.0f, 0.0f,
                                             juce::Colour (0xff3b200e), 1100.0f, 300.0f, false));
    g.fillAll();
    g.setColour (juce::Colour (0x668a5525));
    g.fillRect (250, 0, 500, 680);

    juce::Random random (303);   // одинаковый рисунок дерева при каждом открытии
    for (int i = 0; i < 1400; ++i)
    {
        const float x = random.nextFloat() * 1200.0f - 100.0f, y = random.nextFloat() * 700.0f;
        const float len = 40.0f + random.nextFloat() * 260.0f;
        g.setColour (random.nextFloat() < 0.6f ? juce::Colour (0xff1e0c00).withAlpha (0.28f)
                                               : juce::Colour (0xffffbe6e).withAlpha (0.13f));
        g.drawLine (x, y, x + len, y - len * 0.03f, 0.6f + random.nextFloat() * 3.0f);
    }
}

void AcidPanel::paint (juce::Graphics& g)
{
    g.drawImageAt (wood, 0, 0);

    const auto box = quad (0.0f, 0.0f, 932.0f, 499.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.85f), 55, { 18, 55 }).drawForPath (g, box);

    g.setColour (juce::Colour (0xff54575c));      // боковая грань корпуса
    for (int i = 22; i > 0; --i)
        g.fillPath (box, juce::AffineTransform::translation (0.0f, (float) i));

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9dbde), 250.0f, 100.0f,
                                             juce::Colour (0xff8d9095), 850.0f, 600.0f, false));
    g.fillPath (box);
    g.setColour (juce::Colour (0xfff4f5f6));
    g.drawLine ({ tilt (6.0f, 1.0f), tilt (926.0f, 1.0f) }, 2.0f);

    g.setColour (ink);
    g.fillPath (quad (36.0f, 82.0f, 896.0f, 86.0f));
    g.fillPath (quad (36.0f, 243.0f, 596.0f, 244.5f));
    g.fillPath (quad (36.0f, 366.0f, 596.0f, 367.5f));

    auto text = [&g] (const juce::String& t, float x, float y, float size, juce::Justification just)
    {
        const auto c = tilt (x, y);
        g.setFont (juce::FontOptions (size, juce::Font::bold));
        const float left = just == juce::Justification::centred ? c.x - 80.0f : c.x;
        g.drawText (t, juce::Rectangle<float> (left, c.y - 10.0f, 160.0f, 20.0f), just, false);
    };

    text ("DRIVE", 36.0f, 253.0f, 14.0f, juce::Justification::centredLeft);
    text ("DELAY", 36.0f, 377.0f, 14.0f, juce::Justification::centredLeft);
    text ("WAVEFORM", 821.0f, 32.0f, 13.0f, juce::Justification::centred);

    // Название стоит строго над верхней меткой: по ширине берём центр самой ручки, а не проекцию строки
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    for (auto* k : knobs)
    {
        const float cx = (float) k->slider.getBounds().getX() + (float) k->slider.getWidth() * 0.5f;
        const float cy = tilt (k->x, k->y - k->d * 0.73f - 15.0f).y;
        g.drawText (k->name, juce::Rectangle<float> (cx - 80.0f, cy - 10.0f, 160.0f, 20.0f),
                    juce::Justification::centred, false);
    }

    // Названия лежат на корпусе: буквы превращаются в контуры и проецируются вместе с панелью
    const juce::Font titleFont (juce::FontOptions (titleFace).withHeight (50.0f));
    // Слова Acid и Line выводятся отдельно: у каждого свой наклон (плюс: верх уходит влево)
    const float lineX = 497.0f + juce::GlyphArrangement::getStringWidth (titleFont, "Acid ");
    struct Title { const char* text; float x, lean; };
    for (const auto& item : { Title { "To Be - 303", 36.0f, -0.09f },
                              Title { "Acid", 497.0f, 0.03f },
                              Title { "Line", lineX, 0.06f } })
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (titleFont, item.text, item.x, 64.0f);   // базовая линия на плоской панели
        juce::Path flat;
        glyphs.createPath (flat);
        g.fillPath (layFlat (flat, item.lean));
    }

    // Значки пилы и квадрата над переключателем
    const auto o = tilt (771.0f, 9.0f);
    juce::Path waves, triangle;
    waves.startNewSubPath (2, 2);  waves.lineTo (16, 12); waves.lineTo (16, 2); waves.lineTo (30, 12);
    waves.startNewSubPath (70, 12); waves.lineTo (70, 2); waves.lineTo (77, 2); waves.lineTo (77, 12);
    waves.lineTo (84, 12); waves.lineTo (84, 2); waves.lineTo (91, 2); waves.lineTo (91, 12); waves.lineTo (98, 12);
    triangle.addTriangle (44, 3, 50, 12, 56, 3);
    const auto move = juce::AffineTransform::translation (o.x, o.y);
    g.strokePath (waves, juce::PathStrokeType (1.6f), move);
    g.fillPath (triangle, move);
}

TB303AudioProcessorEditor::TB303AudioProcessorEditor (TB303AudioProcessor& p)
    : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (660, 408, 1430, 884);
    getConstrainer()->setFixedAspectRatio (1100.0 / 680.0);
    setSize (880, 544);      // 80 % от эскиза, уголок окна можно тянуть
}

void TB303AudioProcessorEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1100.0f));
}
