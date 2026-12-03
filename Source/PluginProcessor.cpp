#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout MorphVoiceProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "role", 1 }, RU ("Роль дорожки"),
        juce::StringArray { RU ("Голос"), RU ("Минусовка") }, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "amount", 1 }, RU ("Подтяжка к нотам"),
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 85.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "speed", 1 }, RU ("Скорость подстройки"),
        juce::NormalisableRange<float> (5.0f, 300.0f, 1.0f, 0.5f), 40.0f));

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "transpose", 1 }, RU ("Сдвиг вручную"), -12, 12, 0));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "autofit", 1 }, RU ("Автоподгон тональности"), true));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, RU ("Ноты для подстройки"),
        juce::StringArray { RU ("Вся тональность"), RU ("Только звучащие ноты") }, 0));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "gain", 1 }, RU ("Громкость голоса"),
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    return layout;
}

MorphVoiceProcessor::MorphVoiceProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    roleParam      = apvts.getRawParameterValue ("role");
    amountParam    = apvts.getRawParameterValue ("amount");
    speedParam     = apvts.getRawParameterValue ("speed");
    transposeParam = apvts.getRawParameterValue ("transpose");
    autofitParam   = apvts.getRawParameterValue ("autofit");
    modeParam      = apvts.getRawParameterValue ("mode");
    gainParam      = apvts.getRawParameterValue ("gain");

    apvts.addParameterListener ("role", this);
    seenResetGeneration = mv::shared().resetGeneration.load();
}

MorphVoiceProcessor::~MorphVoiceProcessor()
{
    apvts.removeParameterListener ("role", this);
}

void MorphVoiceProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == "role")
        setLatencySamples (newValue < 0.5f ? mv::PitchShifter::kLatency : 0);
}

bool MorphVoiceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void MorphVoiceProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate > 1000.0 ? newSampleRate : 44100.0;
    chroma.prepare (sampleRate);
    pitch.prepare (sampleRate);
    shifter.reset();
    vocalHist.fill (0.0f);
    vocalWeight = 0.0f;
    vocalKeyCounter = 0;
    medianFill = 0;
    unvoicedRun = 0;
    instFrames = 0;
    snapSm = 0.0f;
    snapTarget = 0.0f;
    transposeSm = 0.0f;
    prevGain = juce::Decibels::decibelsToGain (gainParam->load());
    setLatencySamples (isVoiceRole() ? mv::PitchShifter::kLatency : 0);
}

void MorphVoiceProcessor::resetAnalysis()
{
    auto& sh = mv::shared();
    sh.clearInstrument();
    sh.resetGeneration.fetch_add (1);
}

//==============================================================================
void MorphVoiceProcessor::onPitchUpdate (float amount, bool autoFit, int mode, float manual)
{
    auto& sh = mv::shared();
    const bool voiced = pitch.voiced && pitch.confidence > 0.6f;

    if (voiced)
    {
        midiMedian[2] = midiMedian[1];
        midiMedian[1] = midiMedian[0];
        midiMedian[0] = pitch.midi;
        if (medianFill < 3) ++medianFill;

        float m = pitch.midi;
        if (medianFill >= 3)
        {
            std::array<float, 3> s = midiMedian;
            std::sort (s.begin(), s.end());
            m = s[1];
        }
        lastMidi = m;
        unvoicedRun = 0;

        for (auto& v : vocalHist) v *= 0.9997f;
        vocalWeight *= 0.9997f;
        const int pc = ((int) std::lround (m) % 12 + 12) % 12;
        vocalHist[(size_t) pc] += pitch.confidence;
        vocalWeight += pitch.confidence;
        uiVocalMidi.store (m);
    }
    else
    {
        ++unvoicedRun;
        medianFill = 0;
        if (unvoicedRun > 3) uiVocalMidi.store (-1.0f);
    }

    // Тональность голоса
    if (++vocalKeyCounter >= 64)
    {
        vocalKeyCounter = 0;
        if (vocalWeight > 40.0f)
        {
            const auto k = mv::detectKey (vocalHist.data());
            uiVocalRoot.store (k.root);
            uiVocalMinor.store (k.minor ? 1 : 0);
            uiVocalConf.store (k.confidence);
        }
    }

    // Автоподгон тональности голоса под минусовку
    const int instRoot = sh.instRoot.load();
    const bool instMinor = sh.instMinor.load() != 0;
    const int vRoot = uiVocalRoot.load();
    if (autoFit)
    {
        if (instRoot >= 0 && vRoot >= 0)
        {
            const int eqI = mv::majorEquivalent (instRoot, instMinor);
            const int eqV = mv::majorEquivalent (vRoot, uiVocalMinor.load() != 0);
            int d = ((eqI - eqV) % 12 + 12) % 12;
            if (d >= 6) d -= 12;
            if (d == lastCandidate) ++stableCount; else { lastCandidate = d; stableCount = 0; }
            if (stableCount >= 170)
            {
                autoShiftApplied = (float) d;
                uiAutoActive.store (true);
            }
        }
    }
    else
    {
        autoShiftApplied = 0.0f;
        stableCount = 0;
        uiAutoActive.store (false);
    }
    uiAutoShift.store (autoShiftApplied);
    transposeTarget = manual + autoShiftApplied;

    // Какие ноты разрешены
    std::array<bool, 12> allowed {};
    if (instRoot >= 0)
    {
        allowed = mv::scaleMask (instRoot, instMinor);
        if (mode == 1)
        {
            float sc[12];
            std::array<int, 12> order {};
            for (int i = 0; i < 12; ++i) { sc[i] = sh.shortChroma[i].load(); order[(size_t) i] = i; }
            std::sort (order.begin(), order.end(), [&] (int a, int b) { return sc[a] > sc[b]; });
            const float mx = sc[order[0]];
            if (mx > 0.0f)
            {
                std::array<bool, 12> chordNotes {};
                int taken = 0;
                for (int i = 0; i < 6; ++i)
                {
                    const int pc = order[(size_t) i];
                    if (i < 3 || sc[pc] >= 0.45f * mx) { chordNotes[(size_t) pc] = true; ++taken; }
                }
                if (taken >= 3) allowed = chordNotes;
            }
        }
    }
    unsigned mask = 0;
    for (int i = 0; i < 12; ++i) if (allowed[(size_t) i]) mask |= (1u << i);
    uiAllowedMask.store (mask);

    // Подтяжка к ближайшей разрешённой ноте
    if (voiced && mask != 0)
    {
        const float mT = lastMidi + transposeTarget;
        const int base = (int) std::floor (mT);
        float bestN = (float) base;
        float bestDist = 1.0e9f;
        for (int n = base - 6; n <= base + 7; ++n)
        {
            const int pc = ((n % 12) + 12) % 12;
            if (!allowed[(size_t) pc]) continue;
            const float dist = std::fabs ((float) n - mT);
            if (dist < bestDist) { bestDist = dist; bestN = (float) n; }
        }
        snapTarget = (bestN - mT) * (amount / 100.0f);
    }
    else if (unvoicedRun > 15 || mask == 0)
    {
        snapTarget = 0.0f;
    }
}

//==============================================================================
void MorphVoiceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto& sh = mv::shared();

    const int numSamples = buffer.getNumSamples();
    const int nch = std::min (buffer.getNumChannels(), 2);
    if (nch <= 0 || numSamples <= 0) return;

    // Команда «Сбросить анализ»
    const int gen = sh.resetGeneration.load();
    if (gen != seenResetGeneration)
    {
        seenResetGeneration = gen;
        chroma.reset();
        pitch.reset();
        vocalHist.fill (0.0f);
        vocalWeight = 0.0f;
        instFrames = 0;
        stableCount = 0;
        medianFill = 0;
        uiVocalRoot.store (-1);
        uiVocalConf.store (0.0f);
        uiAutoActive.store (false);
    }

    //---------------------------------------------------------------- МИНУСОВКА
    if (!isVoiceRole())
    {
        const float* l = buffer.getReadPointer (0);
        const float* r = buffer.getReadPointer (nch > 1 ? 1 : 0);
        for (int i = 0; i < numSamples; ++i)
        {
            const float mono = 0.5f * (l[i] + r[i]);
            if (chroma.pushSample (mono))
            {
                ++instFrames;
                float s[12], lg[12];
                chroma.getShort (s);
                chroma.getLong (lg);
                for (int k = 0; k < 12; ++k)
                {
                    sh.shortChroma[k].store (s[k]);
                    sh.longChroma[k].store (lg[k]);
                }
                if (instFrames >= 6)
                {
                    const auto key = mv::detectKey (lg);
                    if (key.root >= 0)
                    {
                        sh.instRoot.store (key.root);
                        sh.instMinor.store (key.minor ? 1 : 0);
                        sh.instConf.store (key.confidence);
                    }
                }
            }
        }
        return; // звук проходит без изменений
    }

    //---------------------------------------------------------------- ГОЛОС
    const float amount = amountParam->load();
    const bool autoFit = autofitParam->load() > 0.5f;
    const int mode = (int) std::lround (modeParam->load());
    const float manual = transposeParam->load();
    const float speedMs = std::max (1.0f, speedParam->load());
    const float aT = 1.0f - std::exp (-1.0f / (0.06f * (float) sampleRate));
    const float aS = 1.0f - std::exp (-1.0f / (speedMs * 0.001f * (float) sampleRate));

    float* chPtr[2] = { buffer.getWritePointer (0), buffer.getWritePointer (nch > 1 ? 1 : 0) };

    for (int i = 0; i < numSamples; ++i)
    {
        float in[2] = { chPtr[0][i], chPtr[1][i] };
        float out[2] = { 0.0f, 0.0f };
        const float mono = nch > 1 ? 0.5f * (in[0] + in[1]) : in[0];

        if (pitch.pushSample (mono))
            onPitchUpdate (amount, autoFit, mode, manual);

        transposeTarget = manual + autoShiftApplied;
        transposeSm += (transposeTarget - transposeSm) * aT;
        snapSm += (snapTarget - snapSm) * aS;

        const float shift = mv::clampf (transposeSm + snapSm, -12.0f, 12.0f);
        const float ratio = std::exp2 (shift / 12.0f);
        float wet = mv::clampf (std::fabs (shift) / 0.15f, 0.0f, 1.0f);
        wet = wet * wet * (3.0f - 2.0f * wet);

        shifter.process (in, out, nch, ratio, wet);
        chPtr[0][i] = out[0];
        if (nch > 1) chPtr[1][i] = out[1];
        uiShift.store (shift);
    }

    const float g = juce::Decibels::decibelsToGain (gainParam->load());
    buffer.applyGainRamp (0, numSamples, prevGain, g);
    prevGain = g;
}

//==============================================================================
juce::AudioProcessorEditor* MorphVoiceProcessor::createEditor()
{
    return new MorphVoiceEditor (*this);
}

void MorphVoiceProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml != nullptr) copyXmlToBinary (*xml, destData);
}

void MorphVoiceProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MorphVoiceProcessor();
}
