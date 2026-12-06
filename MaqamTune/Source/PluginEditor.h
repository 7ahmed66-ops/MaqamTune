#pragma once
#include <array>
#include <memory>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class MaqamTuneAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit MaqamTuneAudioProcessorEditor(MaqamTuneAudioProcessor&);
    ~MaqamTuneAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // الـ attachment لازم يتدمّر قبل الـ slider، فبنعلنه بعده
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void timerCallback() override { repaint(); }
    void initKnob(Knob& k, const juce::String& paramId, const juce::String& text,
                  juce::Slider::SliderStyle style, int textBoxWidth);

    MaqamTuneAudioProcessor& proc;

    juce::ComboBox tonicBox, maqamBox;
    juce::Label tonicLabel, maqamLabel;
    juce::ToggleButton formantButton { "Preserve Formants" };

    std::array<Knob, 5> mainKnobs; // speed, amount, tolerance, ornament, refA
    std::array<Knob, 6> degKnobs;  // تعديل الدرجات 2..7

    std::unique_ptr<ComboAttachment> tonicAttachment, maqamAttachment;
    std::unique_ptr<ButtonAttachment> formantAttachment;

    juce::Rectangle<int> scaleArea { 20, 70, 620, 90 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaqamTuneAudioProcessorEditor)
};
