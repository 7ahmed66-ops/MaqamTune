#pragma once
#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <signalsmith-stretch.h>
#include "Maqam.h"
#include "PitchTracker.h"

class MaqamTuneAudioProcessor : public juce::AudioProcessor
{
public:
    MaqamTuneAudioProcessor();
    ~MaqamTuneAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MaqamTune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // درجات المقام الحالي (بعد التعديلات اليدوية). بترجّع عدد الدرجات.
    int buildDegrees(std::array<float, 12>& out) const;

    juce::AudioProcessorValueTreeState apvts;

    // للواجهة فقط
    std::atomic<float> uiRelCents { -1.0f };   // الدرجة الحالية بالسنت من القرار (-1 = مفيش)
    std::atomic<float> uiHz { 0.0f };
    std::atomic<float> uiCorrection { 0.0f };  // التصحيح المطبّق بالسنت

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void analyse(const PitchTracker::Result& r, float refA, int tonic,
                 const std::array<float, 12>& degrees, int numDegrees,
                 float tolerance, float amount, float ornament);

    static constexpr int kSub = 64;

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    PitchTracker tracker;

    std::array<std::array<float, kSub>, 2> scratch {};
    int numChannelsConfigured = 2;
    double sr = 44100.0;

    // حالة التحكم
    bool voiced = false;
    bool hadLast = false;
    bool hasPrevTarget = false;
    int unvoicedCount = 0;
    float lastAbs = 0.0f;
    float absVelocity = 0.0f;
    float prevTarget = 0.0f;
    float targetCorr = 0.0f;
    float appliedCorr = 0.0f;
    double hopSec = 0.01;

    std::atomic<float>* pTonic = nullptr;
    std::atomic<float>* pMaqam = nullptr;
    std::atomic<float>* pSpeed = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pTolerance = nullptr;
    std::atomic<float>* pOrnament = nullptr;
    std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pRefA = nullptr;
    std::array<std::atomic<float>*, 6> pDeg {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MaqamTuneAudioProcessor)
};
