#pragma once

#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace col
{
inline const juce::Colour bg0    { 0xff090c13 };
inline const juce::Colour bg1    { 0xff121827 };
inline const juce::Colour card   { 0xff161d2e };
inline const juce::Colour card2  { 0xff1d263a };
inline const juce::Colour stroke { 0xff29334d };
inline const juce::Colour cyan   { 0xff00e5ff };
inline const juce::Colour violet { 0xff8a5cff };
inline const juce::Colour pink   { 0xffff4fa3 };
inline const juce::Colour text   { 0xffeaeef8 };
inline const juce::Colour dim    { 0xff8d97b5 };
inline const juce::Colour ok     { 0xff00e676 };
} // namespace col

inline juce::Font mvFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class MorphVoiceEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit MorphVoiceEditor (MorphVoiceProcessor&);
    ~MorphVoiceEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void setRole (int index);
    void updateVisibility();

    void drawCard (juce::Graphics&, juce::Rectangle<float> r, const juce::String& title);
    void drawStep (juce::Graphics&, juce::Rectangle<int> r, int number, bool done,
                   const juce::String& title, const juce::String& body);
    void drawNotes (juce::Graphics&, juce::Rectangle<int> r, bool voiceRole);
    void drawStatus (juce::Graphics&, juce::Rectangle<int> r, bool voiceRole);
    void drawKnobCaption (juce::Graphics&, juce::Rectangle<int> r, const juce::String& title, const juce::String& hint);

    MorphVoiceProcessor& proc;
    NeonLookAndFeel laf;

    juce::TextButton voiceBtn, instBtn, resetBtn;
    juce::Slider amountS, speedS, transposeS, gainS;
    juce::ToggleButton autoT;
    juce::ComboBox modeBox;

    std::unique_ptr<SliderAttachment> amountA, speedA, transposeA, gainA;
    std::unique_ptr<ButtonAttachment> autoA;
    std::unique_ptr<ComboBoxAttachment> modeA;

    juce::Rectangle<int> knobArea[4];
    juce::Rectangle<int> controlsCard, stepsCard, notesCard, statusCard, modeCaptionArea;
    int lastVoice = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphVoiceEditor)
};
