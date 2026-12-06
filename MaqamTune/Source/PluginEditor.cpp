#include "PluginEditor.h"

MaqamTuneAudioProcessorEditor::MaqamTuneAudioProcessorEditor(MaqamTuneAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p)
{
    setSize(660, 470);

    // Tonic + Maqam
    tonicBox.addItemList({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    maqamBox.addItemList(maqam::names(), 1);
    addAndMakeVisible(tonicBox);
    addAndMakeVisible(maqamBox);

    tonicLabel.setText("Tonic", juce::dontSendNotification);
    maqamLabel.setText("Maqam", juce::dontSendNotification);
    for (auto* l : { &tonicLabel, &maqamLabel })
    {
        l->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(*l);
    }

    tonicAttachment = std::make_unique<ComboAttachment>(proc.apvts, "tonic", tonicBox);
    maqamAttachment = std::make_unique<ComboAttachment>(proc.apvts, "maqam", maqamBox);

    addAndMakeVisible(formantButton);
    formantAttachment = std::make_unique<ButtonAttachment>(proc.apvts, "formant", formantButton);

    // الإعدادات الرئيسية
    initKnob(mainKnobs[0], "speed",     "Retune Speed", juce::Slider::RotaryHorizontalVerticalDrag, 70);
    initKnob(mainKnobs[1], "amount",    "Amount",       juce::Slider::RotaryHorizontalVerticalDrag, 70);
    initKnob(mainKnobs[2], "tolerance", "Tolerance",    juce::Slider::RotaryHorizontalVerticalDrag, 70);
    initKnob(mainKnobs[3], "ornament",  "Ornaments",    juce::Slider::RotaryHorizontalVerticalDrag, 70);
    initKnob(mainKnobs[4], "refA",      "Ref A",        juce::Slider::RotaryHorizontalVerticalDrag, 70);

    // تعديل الدرجات (سنت)
    for (int k = 1; k <= 6; ++k)
        initKnob(degKnobs[(size_t) (k - 1)], "deg" + juce::String(k), "Deg " + juce::String(k + 1),
                 juce::Slider::RotaryHorizontalVerticalDrag, 60);

    startTimerHz(30);
}

MaqamTuneAudioProcessorEditor::~MaqamTuneAudioProcessorEditor()
{
    stopTimer();
}

void MaqamTuneAudioProcessorEditor::initKnob(Knob& k, const juce::String& paramId, const juce::String& text,
                                             juce::Slider::SliderStyle style, int textBoxWidth)
{
    k.slider.setSliderStyle(style);
    k.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, textBoxWidth, 18);
    addAndMakeVisible(k.slider);

    k.label.setText(text, juce::dontSendNotification);
    k.label.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(k.label);

    k.attachment = std::make_unique<SliderAttachment>(proc.apvts, paramId, k.slider);
}

void MaqamTuneAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff15181d));

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("MaqamTune", 20, 10, 300, 30, juce::Justification::centredLeft);

    // ===== شريط المقام =====
    auto bar = scaleArea.toFloat();
    g.setColour(juce::Colour(0xff222831));
    g.fillRoundedRectangle(bar, 8.0f);

    auto xFor = [&](float cents) { return bar.getX() + 20.0f + (cents / 1200.0f) * (bar.getWidth() - 40.0f); };

    std::array<float, 12> degrees {};
    const int count = proc.buildDegrees(degrees);

    const float midY = bar.getCentreY();
    g.setColour(juce::Colour(0xff444b57));
    g.drawLine(xFor(0.0f), midY, xFor(1200.0f), midY, 2.0f);

    // درجات المقام
    for (int i = 0; i <= count; ++i)
    {
        const float c = (i == count) ? 1200.0f : degrees[(size_t) i];
        const float x = xFor(c);
        g.setColour(juce::Colour(0xff4fc3f7));
        g.drawLine(x, midY - 14.0f, x, midY + 14.0f, 2.0f);
        g.setColour(juce::Colours::lightgrey);
        g.setFont(11.0f);
        g.drawText(juce::String((int) std::round(c)), (int) x - 20, (int) (midY + 16.0f), 40, 14,
                   juce::Justification::centred);
    }

    // الدرجة الحالية
    const float rel = proc.uiRelCents.load();
    const float hz = proc.uiHz.load();
    const float corr = proc.uiCorrection.load();

    if (rel >= 0.0f)
    {
        const float x = xFor(rel);
        g.setColour(juce::Colour(0xffffb74d));
        g.fillEllipse(x - 6.0f, midY - 6.0f, 12.0f, 12.0f);

        g.setColour(juce::Colours::white);
        g.setFont(13.0f);
        g.drawText(juce::String(hz, 1) + " Hz   |   correction: " + juce::String(corr, 1) + " ct",
                   scaleArea.getX(), scaleArea.getY() + 6, scaleArea.getWidth(), 18,
                   juce::Justification::centred);
    }
    else
    {
        g.setColour(juce::Colours::grey);
        g.setFont(13.0f);
        g.drawText("no pitch detected", scaleArea.getX(), scaleArea.getY() + 6, scaleArea.getWidth(), 18,
                   juce::Justification::centred);
    }
}

void MaqamTuneAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduce(20, 10);

    // الصف العلوي
    auto top = area.removeFromTop(36);
    top.removeFromLeft(220); // مكان العنوان
    formantButton.setBounds(top.removeFromRight(160));
    maqamBox.setBounds(top.removeFromRight(150).reduced(0, 4));
    maqamLabel.setBounds(top.removeFromRight(55));
    tonicBox.setBounds(top.removeFromRight(70).reduced(0, 4));
    tonicLabel.setBounds(top.removeFromRight(55));

    // مكان شريط المقام
    area.removeFromTop(scaleArea.getHeight() + 40);

    // الإعدادات الرئيسية
    auto mainRow = area.removeFromTop(150);
    const int mw = mainRow.getWidth() / (int) mainKnobs.size();
    for (auto& k : mainKnobs)
    {
        auto cell = mainRow.removeFromLeft(mw);
        k.label.setBounds(cell.removeFromTop(20));
        k.slider.setBounds(cell);
    }

    area.removeFromTop(10);

    // تعديل الدرجات
    auto degRow = area.removeFromTop(130);
    const int dw = degRow.getWidth() / (int) degKnobs.size();
    for (auto& k : degKnobs)
    {
        auto cell = degRow.removeFromLeft(dw);
        k.label.setBounds(cell.removeFromTop(20));
        k.slider.setBounds(cell);
    }
}
