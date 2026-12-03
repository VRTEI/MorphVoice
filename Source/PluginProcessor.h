#pragma once

#include <atomic>
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "SharedState.h"

inline juce::String RU (const char* utf8) { return juce::String::fromUTF8 (utf8); }

class MorphVoiceProcessor : public juce::AudioProcessor,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    MorphVoiceProcessor();
    ~MorphVoiceProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MorphVoice"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isVoiceRole() const { return roleParam->load() < 0.5f; }
    void resetAnalysis();

    juce::AudioProcessorValueTreeState apvts;

    // Данные для интерфейса (читаются из потока интерфейса)
    std::atomic<float>    uiVocalMidi { -1.0f };   // текущая нота голоса (-1 = нет)
    std::atomic<float>    uiShift { 0.0f };        // текущий сдвиг голоса в полутонах
    std::atomic<int>      uiVocalRoot { -1 };
    std::atomic<int>      uiVocalMinor { 0 };
    std::atomic<float>    uiVocalConf { 0.0f };
    std::atomic<float>    uiAutoShift { 0.0f };
    std::atomic<bool>     uiAutoActive { false };
    std::atomic<unsigned> uiAllowedMask { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void onPitchUpdate (float amount, bool autoFit, int mode, float manual);

    std::atomic<float>* roleParam = nullptr;
    std::atomic<float>* amountParam = nullptr;
    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* transposeParam = nullptr;
    std::atomic<float>* autofitParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* gainParam = nullptr;

    double sampleRate = 44100.0;
    mv::ChromaAnalyzer chroma;
    mv::PitchTracker pitch;
    mv::PitchShifter shifter;

    int seenResetGeneration = 0;
    int instFrames = 0;
    float prevGain = 1.0f;

    // Состояние голосовой части
    std::array<float, 12> vocalHist {};
    float vocalWeight = 0.0f;
    int vocalKeyCounter = 0;
    std::array<float, 3> midiMedian { 0.0f, 0.0f, 0.0f };
    int medianFill = 0;
    float lastMidi = 0.0f;
    int unvoicedRun = 0;
    int lastCandidate = 0;
    int stableCount = 0;
    float autoShiftApplied = 0.0f;
    float transposeTarget = 0.0f;
    float snapTarget = 0.0f;
    float transposeSm = 0.0f;
    float snapSm = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphVoiceProcessor)
};
