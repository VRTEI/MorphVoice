#include "PluginEditor.h"

#include <cmath>

namespace
{
juce::String semitoneText (int n)
{
    if (n == 0) return RU ("0 (без сдвига)");
    const int a = std::abs (n) % 100;
    const int b = a % 10;
    const char* word = (a >= 11 && a <= 14) ? "полутонов"
                       : (b == 1)            ? "полутон"
                       : (b >= 2 && b <= 4)  ? "полутона"
                                             : "полутонов";
    return juce::String (n > 0 ? "+" : "") + juce::String (n) + " " + RU (word);
}

juce::String keyText (int root, bool minor)
{
    if (root < 0) return {};
    return juce::String (mv::noteName (root)) + (minor ? RU (" минор") : RU (" мажор"));
}
} // namespace

//==============================================================================
NeonLookAndFeel::NeonLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, col::card2);
    setColour (juce::ComboBox::outlineColourId, col::stroke);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::cyan);
    setColour (juce::PopupMenu::backgroundColourId, col::card);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::violet);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOnId, col::bg0);
    setColour (juce::TextButton::textColourOffId, col::text);
}

void NeonLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                        float a0, float a1, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float arcR = radius - 4.0f;

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (col::stroke);
    g.strokePath (track, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float ang = a0 + pos * (a1 - a0);
    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, ang, true);
    g.setGradientFill (juce::ColourGradient (col::violet, c.x - arcR, c.y, col::cyan, c.x + arcR, c.y, false));
    g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::card2);
    g.fillEllipse (c.x - radius * 0.58f, c.y - radius * 0.58f, radius * 1.16f, radius * 1.16f);
    g.setColour (col::stroke);
    g.drawEllipse (c.x - radius * 0.58f, c.y - radius * 0.58f, radius * 1.16f, radius * 1.16f, 1.0f);

    juce::Path p;
    p.addRoundedRectangle (-1.5f, -radius * 0.52f, 3.0f, radius * 0.28f, 1.5f);
    p.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    g.setColour (col::text);
    g.fillPath (p);
}

void NeonLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const float th = 24.0f, tw = 44.0f;
    const juce::Rectangle<float> track (r.getX() + 2.0f, r.getCentreY() - th * 0.5f, tw, th);
    const bool on = b.getToggleState();

    g.setColour (on ? col::cyan : col::stroke);
    g.fillRoundedRectangle (track, th * 0.5f);
    const float kx = on ? track.getRight() - th + 3.0f : track.getX() + 3.0f;
    g.setColour (on ? col::bg0 : col::dim);
    g.fillEllipse (kx, track.getY() + 3.0f, th - 6.0f, th - 6.0f);

    g.setColour (highlighted ? juce::Colours::white : col::text);
    g.setFont (mvFont (14.0f, true));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (tw + 14.0f).toNearestInt(),
                      juce::Justification::centredLeft, 2, 0.9f);
}

void NeonLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                            bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (col::violet, r.getX(), r.getY(), col::cyan, r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
    }
    else
    {
        g.setColour (down ? col::stroke : (highlighted ? col::card2.brighter (0.15f) : col::card2));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (col::stroke);
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
    }
}

//==============================================================================
MorphVoiceEditor::MorphVoiceEditor (MorphVoiceProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (940, 640);
    setResizable (false, false);

    voiceBtn.setButtonText (RU ("ГОЛОС"));
    instBtn.setButtonText (RU ("МИНУСОВКА"));
    resetBtn.setButtonText (RU ("Сбросить анализ"));
    voiceBtn.setClickingTogglesState (false);
    instBtn.setClickingTogglesState (false);
    voiceBtn.onClick = [this] { setRole (0); };
    instBtn.onClick = [this] { setRole (1); };
    resetBtn.onClick = [this] { proc.resetAnalysis(); };
    addAndMakeVisible (voiceBtn);
    addAndMakeVisible (instBtn);
    addAndMakeVisible (resetBtn);

    auto setupKnob = [this] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 130, 22);
        s.setTextBoxIsEditable (false);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
    };
    setupKnob (amountS);
    setupKnob (speedS);
    setupKnob (transposeS);
    setupKnob (gainS);

    amountS.setTextValueSuffix (" %");
    speedS.setTextValueSuffix (RU (" мс"));
    gainS.setTextValueSuffix (RU (" дБ"));
    transposeS.textFromValueFunction = [] (double v) { return semitoneText ((int) std::lround (v)); };

    autoT.setButtonText (RU ("Автоподгон тональности"));
    addAndMakeVisible (autoT);

    modeBox.addItem (RU ("Вся тональность"), 1);
    modeBox.addItem (RU ("Только звучащие ноты"), 2);
    addAndMakeVisible (modeBox);

    amountA    = std::make_unique<SliderAttachment> (proc.apvts, "amount", amountS);
    speedA     = std::make_unique<SliderAttachment> (proc.apvts, "speed", speedS);
    transposeA = std::make_unique<SliderAttachment> (proc.apvts, "transpose", transposeS);
    gainA      = std::make_unique<SliderAttachment> (proc.apvts, "gain", gainS);
    autoA      = std::make_unique<ButtonAttachment> (proc.apvts, "autofit", autoT);
    modeA      = std::make_unique<ComboBoxAttachment> (proc.apvts, "mode", modeBox);

    updateVisibility();
    startTimerHz (30);
}

MorphVoiceEditor::~MorphVoiceEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MorphVoiceEditor::setRole (int index)
{
    if (auto* prm = proc.apvts.getParameter ("role"))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (index == 0 ? 0.0f : 1.0f);
        prm->endChangeGesture();
    }
}

void MorphVoiceEditor::updateVisibility()
{
    const int v = proc.isVoiceRole() ? 1 : 0;
    if (v == lastVoice) return;
    lastVoice = v;
    const bool vis = v == 1;
    amountS.setVisible (vis);
    speedS.setVisible (vis);
    transposeS.setVisible (vis);
    gainS.setVisible (vis);
    autoT.setVisible (vis);
    modeBox.setVisible (vis);
    repaint();
}

void MorphVoiceEditor::timerCallback()
{
    const bool voice = proc.isVoiceRole();
    voiceBtn.setToggleState (voice, juce::dontSendNotification);
    instBtn.setToggleState (! voice, juce::dontSendNotification);
    updateVisibility();
    repaint();
}

void MorphVoiceEditor::resized()
{
    voiceBtn.setBounds (556, 24, 172, 42);
    instBtn.setBounds (738, 24, 172, 42);

    stepsCard   = { 24, 92, 324, 316 };
    notesCard   = { 364, 92, 552, 196 };
    statusCard  = { 364, 300, 552, 108 };
    controlsCard = { 24, 420, 892, 204 };

    resetBtn.setBounds (statusCard.getRight() - 196, statusCard.getY() + 62, 180, 34);

    const int colW = 148;
    for (int i = 0; i < 4; ++i)
        knobArea[i] = { controlsCard.getX() + 16 + i * colW, controlsCard.getY() + 60, colW - 8, 140 };

    amountS.setBounds (knobArea[0].getX(), knobArea[0].getY(), knobArea[0].getWidth(), 104);
    speedS.setBounds (knobArea[1].getX(), knobArea[1].getY(), knobArea[1].getWidth(), 104);
    transposeS.setBounds (knobArea[2].getX(), knobArea[2].getY(), knobArea[2].getWidth(), 104);
    gainS.setBounds (knobArea[3].getX(), knobArea[3].getY(), knobArea[3].getWidth(), 104);

    const int rx = controlsCard.getX() + 4 * colW + 40;
    const int rw = controlsCard.getRight() - rx - 20;
    autoT.setBounds (rx, controlsCard.getY() + 46, rw, 34);
    modeCaptionArea = { rx, controlsCard.getY() + 96, rw, 20 };
    modeBox.setBounds (rx, controlsCard.getY() + 120, rw, 32);
}

//==============================================================================
void MorphVoiceEditor::drawCard (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    g.setColour (col::card);
    g.fillRoundedRectangle (r, 18.0f);
    g.setColour (col::stroke);
    g.drawRoundedRectangle (r.reduced (0.5f), 18.0f, 1.0f);
    g.setColour (col::dim);
    g.setFont (mvFont (12.0f, true));
    g.drawText (title, r.getX() + 20.0f, r.getY() + 14.0f, r.getWidth() - 40.0f, 18.0f,
                juce::Justification::centredLeft);
}

void MorphVoiceEditor::drawStep (juce::Graphics& g, juce::Rectangle<int> r, int number, bool done,
                                 const juce::String& title, const juce::String& body)
{
    const juce::Rectangle<float> dot ((float) r.getX(), (float) r.getY() + 1.0f, 28.0f, 28.0f);
    if (done)
    {
        g.setColour (col::ok);
        g.fillEllipse (dot);
    }
    else
    {
        g.setColour (col::card2);
        g.fillEllipse (dot);
        g.setColour (col::violet);
        g.drawEllipse (dot.reduced (1.0f), 2.0f);
    }
    g.setColour (done ? col::bg0 : col::text);
    g.setFont (mvFont (15.0f, true));
    g.drawText (juce::String (number), dot.toNearestInt(), juce::Justification::centred);

    g.setColour (col::text);
    g.setFont (mvFont (15.0f, true));
    g.drawText (title, r.getX() + 40, r.getY(), r.getWidth() - 40, 22, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (mvFont (13.0f));
    g.drawFittedText (body, r.getX() + 40, r.getY() + 24, r.getWidth() - 40, r.getHeight() - 24,
                      juce::Justification::topLeft, 4, 0.9f);
}

void MorphVoiceEditor::drawNotes (juce::Graphics& g, juce::Rectangle<int> r, bool voiceRole)
{
    auto& sh = mv::shared();
    const int instRoot = sh.instRoot.load();

    unsigned mask = 0;
    if (voiceRole)
        mask = proc.uiAllowedMask.load();
    else if (instRoot >= 0)
    {
        const auto m = mv::scaleMask (instRoot, sh.instMinor.load() != 0);
        for (int i = 0; i < 12; ++i) if (m[(size_t) i]) mask |= (1u << i);
    }

    const int innerX = r.getX() + 24;
    const int innerW = r.getWidth() - 48;
    const float colW = (float) innerW / 12.0f;
    const float barTop = (float) r.getY() + 46.0f;
    const float barH = 76.0f;
    const float barBottom = barTop + barH;

    const float vm = proc.uiVocalMidi.load();
    int pcVoice = -1, pcTarget = -1;
    if (voiceRole && vm >= 0.0f)
    {
        pcVoice = ((int) std::lround (vm) % 12 + 12) % 12;
        pcTarget = ((int) std::lround (vm + proc.uiShift.load()) % 12 + 12) % 12;
    }

    for (int i = 0; i < 12; ++i)
    {
        const float x = (float) innerX + (float) i * colW + 5.0f;
        const float w = colW - 10.0f;
        const float level = mv::clampf (sh.shortChroma[i].load(), 0.0f, 1.0f);
        const float h = 6.0f + level * (barH - 6.0f);
        const bool allowed = (mask & (1u << i)) != 0;

        g.setColour (col::card2);
        g.fillRoundedRectangle (x, barTop, w, barH, 6.0f);

        const juce::Rectangle<float> bar (x, barBottom - h, w, h);
        if (allowed)
        {
            g.setGradientFill (juce::ColourGradient (col::cyan, x, bar.getY(), col::violet, x, barBottom, false));
            g.fillRoundedRectangle (bar, 6.0f);
        }
        else
        {
            g.setColour (col::dim.withAlpha (0.35f));
            g.fillRoundedRectangle (bar, 6.0f);
        }

        g.setColour (allowed ? col::text : col::dim);
        g.setFont (mvFont (12.5f, allowed));
        g.drawText (mv::noteName (i), (int) x - 4, (int) barBottom + 4, (int) w + 8, 18, juce::Justification::centred);

        const float cx = x + w * 0.5f;
        if (i == pcTarget && i != pcVoice)
        {
            g.setColour (col::violet);
            g.drawEllipse (cx - 6.0f, barBottom + 30.0f, 12.0f, 12.0f, 2.0f);
        }
        if (i == pcVoice)
        {
            g.setColour (col::pink);
            g.fillEllipse (cx - 6.0f, barBottom + 30.0f, 12.0f, 12.0f);
            if (i == pcTarget)
            {
                g.setColour (col::text);
                g.drawEllipse (cx - 8.0f, barBottom + 28.0f, 16.0f, 16.0f, 1.5f);
            }
        }
    }

    g.setColour (col::dim);
    g.setFont (mvFont (12.0f));
    const juce::String legend = voiceRole
        ? RU ("Яркие столбики — «правильные» ноты минусовки.  Розовая точка — нота голоса, кольцо — куда он подстроен.")
        : RU ("Яркие столбики — ноты тональности минусовки. Высота — что звучит прямо сейчас.");
    g.drawFittedText (legend, r.getX() + 24, (int) barBottom + 48, r.getWidth() - 48, 30,
                      juce::Justification::topLeft, 2, 0.9f);
}

void MorphVoiceEditor::drawStatus (juce::Graphics& g, juce::Rectangle<int> r, bool voiceRole)
{
    auto& sh = mv::shared();
    const int instRoot = sh.instRoot.load();
    const bool instMinor = sh.instMinor.load() != 0;
    const int vRoot = proc.uiVocalRoot.load();

    auto row = [&] (int idx, const juce::String& label, const juce::String& value, juce::Colour c)
    {
        const int y = r.getY() + 40 + idx * 22;
        g.setColour (col::dim);
        g.setFont (mvFont (12.0f, true));
        g.drawText (label, r.getX() + 24, y, 100, 20, juce::Justification::centredLeft);
        g.setColour (c);
        g.setFont (mvFont (14.5f, true));
        g.drawText (value, r.getX() + 120, y, 250, 20, juce::Justification::centredLeft);
    };

    if (instRoot >= 0)
        row (0, RU ("МИНУСОВКА"), keyText (instRoot, instMinor) + RU (" · ") + juce::String ((int) std::lround (sh.instConf.load() * 100.0f)) + " %", col::cyan);
    else
        row (0, RU ("МИНУСОВКА"), RU ("ещё не слышно"), col::dim);

    if (voiceRole)
    {
        if (vRoot >= 0)
            row (1, RU ("ГОЛОС"), keyText (vRoot, proc.uiVocalMinor.load() != 0) + RU (" · ") + juce::String ((int) std::lround (proc.uiVocalConf.load() * 100.0f)) + " %", col::pink);
        else
            row (1, RU ("ГОЛОС"), RU ("ещё не слышно"), col::dim);

        const int manual = (int) std::lround (proc.apvts.getRawParameterValue ("transpose")->load());
        const int autoShift = (int) std::lround (proc.uiAutoShift.load());
        const bool autoOn = proc.apvts.getRawParameterValue ("autofit")->load() > 0.5f;
        const int total = manual + (autoOn ? autoShift : 0);
        if (autoOn && ! proc.uiAutoActive.load() && manual == 0)
            row (2, RU ("ПОДГОН"), RU ("ждём данные…"), col::dim);
        else
            row (2, RU ("ПОДГОН"), semitoneText (total), col::text);
    }
    else
    {
        row (1, RU ("ДОРОЖКА"), RU ("слушает минусовку"), col::text);
    }
}

void MorphVoiceEditor::drawKnobCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title,
                                        const juce::String& hint)
{
    g.setColour (col::text);
    g.setFont (mvFont (14.0f, true));
    g.drawText (title, r.getX(), r.getY() - 22, r.getWidth(), 20, juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (mvFont (11.5f));
    g.drawFittedText (hint, r.getX(), r.getY() + 106, r.getWidth(), 36, juce::Justification::centredTop, 3, 0.9f);
}

void MorphVoiceEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::bg0, 0.0f, 0.0f, col::bg1, 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.setColour (col::violet.withAlpha (0.10f));
    g.fillEllipse (-160.0f, -200.0f, 460.0f, 460.0f);
    g.setColour (col::cyan.withAlpha (0.06f));
    g.fillEllipse ((float) getWidth() - 320.0f, (float) getHeight() - 260.0f, 520.0f, 420.0f);

    auto& sh = mv::shared();
    const bool voice = proc.isVoiceRole();
    const bool instKnown = sh.instRoot.load() >= 0;
    const bool vocalKnown = proc.uiVocalRoot.load() >= 0;

    // Заголовок
    g.setColour (col::text);
    g.setFont (mvFont (30.0f, true));
    g.drawText ("MORPH VOICE", 28, 16, 380, 38, juce::Justification::centredLeft);
    g.setColour (col::cyan);
    g.fillRoundedRectangle (30.0f, 58.0f, 52.0f, 3.0f, 1.5f);
    g.setColour (col::dim);
    g.setFont (mvFont (13.5f));
    g.drawText (RU ("Подгоняет голос одного трека под минусовку другого"), 28, 64, 500, 20, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (mvFont (12.0f, true));
    g.drawText (RU ("РОЛЬ ЭТОЙ ДОРОЖКИ"), 556, 4, 354, 18, juce::Justification::centredRight);

    // Карточки
    drawCard (g, stepsCard.toFloat(), RU ("ЧТО НУЖНО СДЕЛАТЬ"));
    drawCard (g, notesCard.toFloat(), RU ("НОТЫ МИНУСОВКИ И ГОЛОСА"));
    drawCard (g, statusCard.toFloat(), RU ("ЧТО ПЛАГИН СЕЙЧАС ПОНЯЛ"));
    drawCard (g, controlsCard.toFloat(), voice ? RU ("НАСТРОЙКИ ПОДГОНКИ") : RU ("ЭТА ДОРОЖКА — МИНУСОВКА"));

    const int sx = stepsCard.getX() + 22;
    const int sw = stepsCard.getWidth() - 44;
    const int sy = stepsCard.getY() + 48;
    const int sh2 = 86;
    if (voice)
    {
        drawStep (g, { sx, sy, sw, sh2 }, 1, true, RU ("Плагин — на обе дорожки"),
                  RU ("На дорожке с голосом — роль «ГОЛОС» (как здесь). На дорожке с минусовкой — тот же плагин с ролью «МИНУСОВКА»."));
        drawStep (g, { sx, sy + sh2, sw, sh2 }, 2, instKnown, RU ("Запусти воспроизведение"),
                  RU ("Пусть играет 10–15 секунд: плагин послушает минусовку и поймёт её тональность. Голос — чистый, без музыки."));
        drawStep (g, { sx, sy + sh2 * 2, sw, sh2 }, 3, instKnown && vocalKnown, RU ("Слушай результат"),
                  RU ("Голос сам подстроится под ноты минусовки. Звучит «роботно» — уменьши «Подтяжку» или сделай «Скорость» медленнее."));
    }
    else
    {
        drawStep (g, { sx, sy, sw, sh2 }, 1, true, RU ("Это дорожка с минусовкой"),
                  RU ("Здесь плагин только слушает музыку и запоминает ноты. Ничего крутить не нужно."));
        drawStep (g, { sx, sy + sh2, sw, sh2 }, 2, false, RU ("Плагин — на дорожку с голосом"),
                  RU ("Поставь такой же плагин на дорожку с голосом и выбери там роль «ГОЛОС»."));
        drawStep (g, { sx, sy + sh2 * 2, sw, sh2 }, 3, instKnown, RU ("Запусти воспроизведение"),
                  RU ("Нужно 10–15 секунд музыки, чтобы плагин узнал тональность. Зелёный кружок — всё получилось."));
    }

    drawNotes (g, notesCard, voice);
    drawStatus (g, statusCard, voice);

    if (voice)
    {
        drawKnobCaption (g, knobArea[0], RU ("Подтяжка"), RU ("Насколько сильно голос притягивается к нотам минусовки"));
        drawKnobCaption (g, knobArea[1], RU ("Скорость"), RU ("Мало — «робот», много — естественнее"));
        drawKnobCaption (g, knobArea[2], RU ("Сдвиг вручную"), RU ("Если автоподгон ошибся — сдвинь голос сам"));
        drawKnobCaption (g, knobArea[3], RU ("Громкость"), RU ("Громкость голоса на выходе"));

        g.setColour (col::text);
        g.setFont (mvFont (14.0f, true));
        g.drawText (RU ("Какие ноты считать «правильными»"), modeCaptionArea, juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (col::dim);
        g.setFont (mvFont (15.0f));
        g.drawFittedText (RU ("Просто играй трек. Плагин передаёт ноты минусовки голосовой дорожке.\n\n"
                              "Если поменял песню — нажми «Сбросить анализ», чтобы плагин забыл старую тональность."),
                          controlsCard.getX() + 28, controlsCard.getY() + 56, controlsCard.getWidth() - 56, 120,
                          juce::Justification::topLeft, 5, 0.9f);
    }
}
