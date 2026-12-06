#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // لف السنت لنطاق [-600, 600)
    inline float wrapSigned(float x)
    {
        x = std::fmod(x + 600.0f, 1200.0f);
        if (x < 0.0f) x += 1200.0f;
        return x - 600.0f;
    }
    inline float wrap1200(float x)
    {
        x = std::fmod(x, 1200.0f);
        return x < 0.0f ? x + 1200.0f : x;
    }
    inline float smoothstep(float a, float b, float x)
    {
        const float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a));
        return t * t * (3.0f - 2.0f * t);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout MaqamTuneAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "tonic", 1 }, "Tonic",
        StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 2));
    p.push_back(std::make_unique<AudioParameterChoice>(ParameterID { "maqam", 1 }, "Maqam",
        maqam::names(), 0));

    p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "speed", 1 }, "Retune Speed",
        NormalisableRange<float>(0.0f, 400.0f, 0.1f, 0.5f), 60.0f, AudioParameterFloatAttributes().withLabel("ms")));
    p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "amount", 1 }, "Amount",
        NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f));
    p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "tolerance", 1 }, "Tolerance",
        NormalisableRange<float>(0.0f, 50.0f, 0.1f), 8.0f, AudioParameterFloatAttributes().withLabel("ct")));
    p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "ornament", 1 }, "Ornament Preserve",
        NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.6f));
    p.push_back(std::make_unique<AudioParameterBool>(ParameterID { "formant", 1 }, "Preserve Formants", true));
    p.push_back(std::make_unique<AudioParameterFloat>(ParameterID { "refA", 1 }, "Reference A",
        NormalisableRange<float>(415.0f, 466.0f, 0.1f), 440.0f, AudioParameterFloatAttributes().withLabel("Hz")));

    for (int k = 1; k <= 6; ++k)
        p.push_back(std::make_unique<AudioParameterFloat>(
            ParameterID { "deg" + String(k), 1 }, "Degree " + String(k + 1) + " offset",
            NormalisableRange<float>(-50.0f, 50.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel("ct")));

    return { p.begin(), p.end() };
}

MaqamTuneAudioProcessor::MaqamTuneAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    pTonic     = apvts.getRawParameterValue("tonic");
    pMaqam     = apvts.getRawParameterValue("maqam");
    pSpeed     = apvts.getRawParameterValue("speed");
    pAmount    = apvts.getRawParameterValue("amount");
    pTolerance = apvts.getRawParameterValue("tolerance");
    pOrnament  = apvts.getRawParameterValue("ornament");
    pFormant   = apvts.getRawParameterValue("formant");
    pRefA      = apvts.getRawParameterValue("refA");
    for (int k = 1; k <= 6; ++k)
        pDeg[(size_t) (k - 1)] = apvts.getRawParameterValue("deg" + juce::String(k));
}

bool MaqamTuneAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

int MaqamTuneAudioProcessor::buildDegrees(std::array<float, 12>& out) const
{
    const auto& defs = maqam::all();
    const int idx = juce::jlimit(0, (int) defs.size() - 1, (int) pMaqam->load());
    const auto& d = defs[(size_t) idx];

    out = d.cents;
    if (d.count == 7) // التعديل اليدوي بينطبق على المقامات السباعية بس
        for (int k = 1; k <= 6; ++k)
            out[(size_t) k] += pDeg[(size_t) (k - 1)]->load();
    return d.count;
}

void MaqamTuneAudioProcessor::prepareToPlay(double sampleRate, int)
{
    sr = sampleRate;
    numChannelsConfigured = juce::jlimit(1, 2, getTotalNumInputChannels());

    stretch.presetDefault(numChannelsConfigured, (float) sampleRate);
    stretch.reset();
    setLatencySamples(stretch.inputLatency() + stretch.outputLatency());

    tracker.prepare(sampleRate);
    hopSec = tracker.hopSeconds();

    voiced = hadLast = hasPrevTarget = false;
    unvoicedCount = 0;
    absVelocity = 0.0f;
    targetCorr = appliedCorr = 0.0f;
}

// تحليل تقدير درجة جديد وحساب التصحيح المطلوب (بالسنت)
void MaqamTuneAudioProcessor::analyse(const PitchTracker::Result& r, float refA, int tonic,
                                      const std::array<float, 12>& degrees, int numDegrees,
                                      float tolerance, float amount, float ornament)
{
    if (r.freq > 0.0f && r.confidence > 0.75f)
    {
        unvoicedCount = 0;
        voiced = true;

        const float absCents = 6900.0f + 1200.0f * std::log2(r.freq / refA);
        const float rel = wrap1200(absCents - (float) tonic * 100.0f);

        // سرعة تغيّر الدرجة (لتمييز الزخارف)
        if (hadLast)
        {
            const float v = std::abs(absCents - lastAbs) / (float) hopSec;
            absVelocity += 0.3f * (v - absVelocity);
        }
        else
            absVelocity = 0.0f;
        lastAbs = absCents;
        hadLast = true;

        // أقرب درجة في المقام (مع hysteresis عشان ما نقلّبش بين درجتين)
        float bestDiff = 1.0e9f, bestTarget = 0.0f;
        for (int k = 0; k < numDegrees; ++k)
        {
            const float d = wrapSigned(degrees[(size_t) k] - rel);
            if (std::abs(d) < std::abs(bestDiff)) { bestDiff = d; bestTarget = degrees[(size_t) k]; }
        }

        constexpr float hysteresis = 15.0f;
        if (hasPrevTarget)
        {
            const float dp = wrapSigned(prevTarget - rel);
            if (std::abs(dp) <= std::abs(bestDiff) + hysteresis) { bestDiff = dp; bestTarget = prevTarget; }
        }
        prevTarget = bestTarget;
        hasPrevTarget = true;

        // منطقة التسامح (soft): بنصحح اللي بره المنطقة بس
        float corr = std::copysign(std::max(0.0f, std::abs(bestDiff) - tolerance), bestDiff);
        corr *= amount;

        // الحفاظ على الزخارف: كل ما الدرجة بتتحرك أسرع، التصحيح بيقل
        corr *= 1.0f - ornament * smoothstep(300.0f, 700.0f, absVelocity);

        targetCorr = juce::jlimit(-300.0f, 300.0f, corr);

        uiRelCents.store(rel);
        uiHz.store(r.freq);
    }
    else if (++unvoicedCount > 4) // ~40ms من غير درجة واضحة
    {
        voiced = false;
        hadLast = false;
        hasPrevTarget = false;
        targetCorr = 0.0f;
        uiRelCents.store(-1.0f);
        uiHz.store(0.0f);
    }
}

void MaqamTuneAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int total = buffer.getNumSamples();
    const int numCh = juce::jmin(buffer.getNumChannels(), numChannelsConfigured);

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, total);

    const int tonic       = (int) pTonic->load();
    const float refA      = pRefA->load();
    const float speedMs   = pSpeed->load();
    const float amount    = pAmount->load();
    const float tolerance = pTolerance->load();
    const float ornament  = pOrnament->load();
    const bool formant    = pFormant->load() > 0.5f;

    std::array<float, 12> degrees {};
    const int numDegrees = buildDegrees(degrees);

    for (int pos = 0; pos < total; pos += kSub)
    {
        const int n = juce::jmin(kSub, total - pos);

        std::array<const float*, 2> in {};
        std::array<float*, 2> out {};

        for (int c = 0; c < numCh; ++c)
        {
            std::copy_n(buffer.getReadPointer(c) + pos, n, scratch[(size_t) c].begin());
            in[(size_t) c] = scratch[(size_t) c].data();
            out[(size_t) c] = buffer.getWritePointer(c) + pos;
        }

        // 1) كشف الدرجة من المزيج الأحادي
        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c)
                mono += scratch[(size_t) c][(size_t) i];
            mono /= (float) numCh;

            PitchTracker::Result r;
            if (tracker.push(mono, r))
                analyse(r, refA, tonic, degrees, numDegrees, tolerance, amount, ornament);
        }

        // 2) تنعيم التصحيح (Retune Speed)
        const float dt = (float) n / (float) sr;
        const float tau = voiced ? speedMs * 0.001f : 0.03f; // لما الصوت يقف بنرجع للصفر بهدوء
        const float a = tau <= 1.0e-4f ? 1.0f : 1.0f - std::exp(-dt / tau);
        appliedCorr += a * (targetCorr - appliedCorr);
        uiCorrection.store(appliedCorr);

        // 3) تغيير الدرجة
        const float ratio = std::exp2(appliedCorr / 1200.0f);
        stretch.setTransposeFactor(ratio);
        // ملحوظة: لو الفورمانت طلع بيتحرك في الاتجاه الغلط، جرّب 1.0f / ratio أو عدّل حسب README بتاع Signalsmith
        stretch.setFormantFactor(formant ? 1.0f / ratio : 1.0f);

        stretch.process(in, n, out, n);
    }
}

juce::AudioProcessorEditor* MaqamTuneAudioProcessor::createEditor()
{
    return new MaqamTuneAudioProcessorEditor(*this);
}

void MaqamTuneAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void MaqamTuneAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MaqamTuneAudioProcessor();
}
